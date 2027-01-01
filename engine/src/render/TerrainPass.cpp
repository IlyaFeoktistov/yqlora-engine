#include "yqlora/render/TerrainPass.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"
#include "yqlora/terrain/TerrainData.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

namespace yqlora {

namespace {

// Сетка четверти узла: (kTerrainQuadrantGrid + 1)^2 вершин в 0..1 по x и z,
// треугольники против часовой стрелки при взгляде сверху.
MeshData quadrantGrid()
{
    constexpr int kSide = kTerrainQuadrantGrid + 1;
    MeshData mesh;
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            Vertex vertex;
            vertex.position = Vec3(
                static_cast<float>(x) / static_cast<float>(kTerrainQuadrantGrid),
                0.0f,
                static_cast<float>(z) / static_cast<float>(kTerrainQuadrantGrid)
            );
            vertex.normal = Vec3(0.0f, 1.0f, 0.0f);
            mesh.vertices.push_back(vertex);
        }
    }
    for (int z = 0; z < kTerrainQuadrantGrid; ++z) {
        for (int x = 0; x < kTerrainQuadrantGrid; ++x) {
            const auto corner = static_cast<std::uint32_t>(z * kSide + x);
            const auto below = corner + static_cast<std::uint32_t>(kSide);
            // Диагональ из (x, z) в (x + 1, z + 1), как у столкновений Jolt:
            // на склоне картинка и земля под ногами совпадают.
            mesh.indices.insert(mesh.indices.end(), {corner, below, below + 1, corner, below + 1, corner + 1});
        }
    }
    mesh.submeshes.push_back({.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(mesh.indices.size())});

    return mesh;
}

std::span<const std::byte> bytesOf(const auto& values)
{
    return std::as_bytes(std::span(values));
}

// Полный вес канала - kFullTerrainWeight, дыра - kTerrainHole.
constexpr std::uint8_t kFullByte = 0xFF;

} // namespace

rhi::VertexLayout terrainInstanceLayout()
{
    return {
        .stride = sizeof(TerrainInstance),
        .attributes = {{kTerrainQuadrantLocation, rhi::VertexFormat::Float4, 0}},
    };
}

TerrainPass::TerrainPass(const RenderContext& context)
    : m_context(context)
    , m_layers(context)
    , m_grid(uploadMesh(context.device, quadrantGrid()))
    , m_mapSampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

TerrainPass::~TerrainPass() = default;

std::unique_ptr<TerrainPass::Maps> TerrainPass::upload(const TerrainData& data) const
{
    const TerrainSettings& settings = data.settings;
    const int samples = terrainSamples(settings);
    const int texels = settings.weightResolution;
    auto maps = std::make_unique<Maps>();
    maps->heights = m_context.device.createTexture({.width = samples, .height = samples, .format = rhi::Format::R16});
    maps->holes = m_context.device.createTexture({.width = samples, .height = samples, .format = rhi::Format::R8});
    for (auto& weights : maps->weights) {
        weights = m_context.device.createTexture({.width = texels, .height = texels, .format = rhi::Format::Rgba8});
    }
    const TerrainRegion allSamples{.x = 0, .z = 0, .width = samples, .height = samples};
    write(*maps, data, TerrainMapKind::Heights, allSamples);
    write(*maps, data, TerrainMapKind::Holes, allSamples);
    write(*maps, data, TerrainMapKind::Weights, {.x = 0, .z = 0, .width = texels, .height = texels});
    maps->tree = buildTerrainHeightTree(data);

    return maps;
}

void TerrainPass::write(Maps& maps, const TerrainData& data, TerrainMapKind map, const TerrainRegion& region) const
{
    const rhi::TextureRegion target{.x = region.x, .y = region.z, .width = region.width, .height = region.height};
    const int samples = terrainSamples(data.settings);
    const auto forEach = [&](int side, auto&& each) {
        for (int row = 0; row < region.height; ++row) {
            for (int column = 0; column < region.width; ++column) {
                each(static_cast<std::size_t>((region.z + row) * side + region.x + column));
            }
        }
    };
    switch (map) {
    case TerrainMapKind::Heights: {
        std::vector<std::uint16_t> heights;
        heights.reserve(static_cast<std::size_t>(region.width * region.height));
        forEach(samples, [&](std::size_t sample) {
            heights.push_back(data.heights[sample]);
        });
        m_context.device.writeTexture(*maps.heights, target, bytesOf(heights));
        break;
    }
    case TerrainMapKind::Holes: {
        std::vector<std::uint8_t> holes;
        holes.reserve(static_cast<std::size_t>(region.width * region.height));
        forEach(samples, [&](std::size_t sample) {
            holes.push_back(data.holes[sample] == kTerrainHole ? kFullByte : std::uint8_t{0});
        });
        m_context.device.writeTexture(*maps.holes, target, bytesOf(holes));
        break;
    }
    case TerrainMapKind::Weights:
        for (int weightMap = 0; weightMap < kTerrainWeightMaps; ++weightMap) {
            std::vector<std::uint8_t> weights;
            weights.reserve(static_cast<std::size_t>(region.width * region.height * kTerrainWeightChannels));
            forEach(data.settings.weightResolution, [&](std::size_t texel) {
                for (int channel = 0; channel < kTerrainWeightChannels; ++channel) {
                    const auto layer = static_cast<std::size_t>(weightMap * kTerrainWeightChannels + channel);
                    weights.push_back(layer < data.weights.size() ? data.weights[layer][texel] : std::uint8_t{0});
                }
            });
            m_context.device.writeTexture(*maps.weights[static_cast<std::size_t>(weightMap)], target, bytesOf(weights));
        }
        break;
    // Мелочь рисуется своими элементами кадра, в карты земли не входит.
    case TerrainMapKind::Details: break;
    }
}

bool TerrainPass::update(Maps& maps, const MapsRevision& seen, const TerrainDrawItem& terrain) const
{
    if (seen.resource != terrain.revision || !terrain.edits) {
        return false;
    }
    const std::optional<std::vector<TerrainEdit>> edits = terrain.edits->since(seen.edits);
    if (!edits) {
        return false;
    }
    for (const TerrainEdit& edit : *edits) {
        write(maps, *terrain.data, edit.map, edit.region);
        if (edit.map == TerrainMapKind::Heights) {
            updateTerrainHeightTree(maps.tree, *terrain.data, edit.region);
        }
    }

    return true;
}

TerrainLayerAtlas::Frame TerrainPass::addTo(RenderGraph& graph, const FrameData& frame)
{
    m_frameMaps.clear();
    for (const TerrainDrawItem& terrain : frame.terrains) {
        const MapsRevision revision{.resource = terrain.revision, .edits = terrain.editRevision};
        m_frameMaps.push_back(&m_maps.get(
            terrain.node,
            revision,
            [&] {
                return upload(*terrain.data);
            },
            [&](Maps& maps, const MapsRevision& seen) {
                return update(maps, seen, terrain);
            }
        ));
    }

    return m_layers.addTo(graph, frame);
}

Bounds TerrainPass::worldBounds(const FrameData& frame, std::size_t i) const
{
    return transformBounds(terrainLocalBounds(m_frameMaps[i]->tree), frame.terrains[i].world);
}

void TerrainPass::draw(
    rhi::CommandList& commands,
    const FrameData& frame,
    const View& view,
    MaterialPass pass,
    rhi::Format color,
    rhi::Format depth,
    const EngineResources& resources
)
{
    m_lastInstances = 0;
    for (std::size_t i = 0; i < frame.terrains.size() && i < m_frameMaps.size(); ++i) {
        const TerrainDrawItem& terrain = frame.terrains[i];
        const Maps& maps = *m_frameMaps[i];
        if (!inMask(view.mask, terrain.layer) || (view.shadowCasters && !terrain.castShadows)) {
            continue;
        }
        const Mat4 toLocal = glm::inverse(terrain.world);
        const Vec3 lodCamera(toLocal * Vec4(view.lodCamera, 1.0f));
        TerrainLodView lodView = view.lodView;
        lodView.camera = lodCamera;
        const std::vector<float>
            ranges = terrainLodRanges(maps.tree, terrain.lodDistance * view.lodRangeScale, terrain.lodError, lodView);
        m_instances.clear();
        selectTerrainInstances(maps.tree, ranges, lodCamera, view.frustum, terrain.world, m_instances);
        if (m_instances.empty()) {
            continue;
        }
        const FrameMaterial& material = frame.materials[terrain.material];
        const rhi::Pipeline* pipeline = m_context.pipelines.get(material, pass, color, depth);
        if (!pipeline) {
            continue;
        }
        commands.bindPipeline(*pipeline);
        const rhi::Shader& shader = *pipeline->desc().shader;
        bindEngineResources(commands, shader, resources);
        bindMaterial(commands, m_context, shader, material, nullptr);

        // Ландшафт не движется сам по себе: векторы движения - только от камеры.
        // TODO: узел ландшафта, который двигают в игре, - его прошлая матрица
        // из MotionHistory, как у подмешей.
        const ObjectUniforms object{
            .model = terrain.world,
            .normalMatrix = Mat4(glm::transpose(glm::inverse(Mat3(terrain.world)))),
            .previousModel = terrain.world,
            .receiveShadows = 1,
            .layers = static_cast<int>(maskOf(terrain.layer)),
        };
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(object));

        const TerrainSettings& settings = terrain.data->settings;
        TerrainUniforms values{
            .size = Vec4(
                settings.size,
                settings.resolution,
                settings.minHeight,
                settings.maxHeight - settings.minHeight
            ),
            .lodCamera = Vec4(lodCamera, 1.0f),
        };
        const std::vector<Vec2> morphs = terrainMorphRanges(ranges);
        for (std::size_t level = 0; level < morphs.size() && level < std::size(values.morph); ++level) {
            values.morph[level] = Vec4(morphs[level], 0.0f, 0.0f);
        }
        values.layerCount = static_cast<int>(std::min<std::size_t>(terrain.layers.size(), kMaxTerrainLayers));
        for (int layer = 0; layer < values.layerCount; ++layer) {
            const FrameTerrainLayer& each = terrain.layers[static_cast<std::size_t>(layer)];
            const auto vector = static_cast<std::size_t>(layer / kTerrainWeightChannels);
            const int channel = layer % kTerrainWeightChannels;
            values.layers[vector][channel] = each.id != 0 ? m_layers.layerOf(each.id) : -1;
            values.tiling[vector][channel] = each.tiling;
            values.triplanar[vector][channel] = each.triplanar ? 1 : 0;
        }
        setUniforms(commands, kTerrainBlock, m_context.uniforms.push(values));
        // Варианту глубины веса не нужны: компилятор выбрасывает их из шейдера.
        const auto bindMap = [&](rhi::BindingSlot slot, const rhi::Texture& map) {
            if (shader.findBinding(slot)) {
                commands.setTexture(slot.set, slot.binding, map, *m_mapSampler);
            }
        };
        bindMap(kTerrainHeightsSlot, *maps.heights);
        bindMap(kTerrainHolesSlot, *maps.holes);
        for (std::size_t map = 0; map < maps.weights.size(); ++map) {
            bindMap(kTerrainWeightsSlots[map], *maps.weights[map]);
        }

        const BufferSlice instances = m_context.vertices.push(std::as_bytes(std::span(m_instances)));
        commands.setVertexBuffer(*m_grid->vertices);
        commands.setIndexBuffer(*m_grid->indices);
        commands.setInstanceBuffer(*instances.buffer, instances.offset);
        commands.drawIndexedInstanced(m_grid->indexCount, static_cast<std::uint32_t>(m_instances.size()));
        m_lastInstances += m_instances.size();
    }
}

} // namespace yqlora
