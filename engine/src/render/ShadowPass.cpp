#include "yqlora/render/ShadowPass.hpp"

#include "yqlora/material/MaterialData.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/GpuMesh.hpp"
#include "yqlora/render/GpuZone.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/TerrainPass.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"

#include <span>

namespace yqlora {

namespace {

// Заслоняющий, чья коробка по диагонали меньше стольких текселей карты, в
// неё не рисуется.
constexpr float kMinCasterTexels = 1.0f;

// Сторона текселя области в метрах у ортографической карты (каскад
// солнца); 0 - у перспективной (точечный, прожектор): там тексель зависит
// от расстояния.
float orthographicTexel(const Mat4& matrix, int width)
{
    const bool orthographic = matrix[0][3] == 0.0f && matrix[1][3] == 0.0f && matrix[2][3] == 0.0f;
    const float scale = glm::length(Vec3(matrix[0][0], matrix[1][0], matrix[2][0]));
    if (!orthographic || scale <= 0.0f || width <= 0) {
        return 0.0f;
    }

    return 2.0f / (scale * static_cast<float>(width));
}

rhi::Viewport cellOf(int index, int columns, int cellSize)
{
    return {
        .x = (index % columns) * cellSize,
        .y = (index / columns) * cellSize,
        .width = cellSize,
        .height = cellSize,
    };
}

// Материал меша с альфа-тестом: порог (из замены, если она есть) больше 0 и
// у шейдера есть вариант глубины.
bool alphaTested(const FrameMaterial& material, const FrameOverrides* overrides)
{
    if (!material.shader || !material.shader->depthDesc) {
        return false;
    }
    const std::optional<float> cutoff = materialNumber(material, overrides, kAlphaCutoffField);

    return cutoff && *cutoff > 0.0f;
}

} // namespace

ShadowPass::ShadowPass(const RenderContext& context, TerrainPass& terrains)
    : m_context(context)
    , m_terrains(terrains)
    , m_shader(context.device.createShader(engineProgram(programs::kShadowDepth, kEngineBlocks)))
    , m_pipeline(context.device.createPipeline({
          .shader = m_shader.get(),
          .vertexLayout = meshVertexLayout(),
          .depthBias = kDepthBias,
          // Тень отбрасывают и тонкие поверхности, видимые с одной стороны.
          .cull = rhi::CullMode::None,
          .colorFormat = rhi::Format::None,
          .depthFormat = kFormat,
      }))
    , m_skinnedShader(context.device.createShader(engineProgram(programs::kShadowDepthSkinned, kEngineBlocks)))
    , m_skinnedPipeline(context.device.createPipeline({
          .shader = m_skinnedShader.get(),
          .vertexLayout = meshVertexLayout(),
          .secondVertexLayout = skinVertexLayout(),
          .depthBias = kDepthBias,
          .cull = rhi::CullMode::None,
          .colorFormat = rhi::Format::None,
          .depthFormat = kFormat,
      }))
    , m_instancedShader(context.device.createShader(engineProgram(programs::kShadowDepthInstanced, kEngineBlocks)))
    , m_instancedPipeline(context.device.createPipeline({
          .shader = m_instancedShader.get(),
          .vertexLayout = meshVertexLayout(),
          .instanceLayout = meshInstanceLayout(),
          .depthBias = kDepthBias,
          .cull = rhi::CullMode::None,
          .colorFormat = rhi::Format::None,
          .depthFormat = kFormat,
      }))
    , m_compareSampler(context.device.createSampler(
          {.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false, .compare = true}
      ))
    , m_depthSampler(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

ShadowPass::~ShadowPass() = default;

RenderGraph::TextureId ShadowPass::addAtlas(RenderGraph& graph, const FrameData& frame, int screenHeight)
{
    const int tileSize = frame.shadows.atlasSize / kShadowAtlasColumns;
    std::vector<Region> regions;
    for (std::size_t i = 0; i < frame.shadowTiles.size(); ++i) {
        regions.push_back(
            {frame.shadowTiles[i].viewProjection, cellOf(static_cast<int>(i), kShadowAtlasColumns, tileSize)}
        );
    }

    return addMap(graph, frame, "shadow atlas", frame.shadows.atlasSize, screenHeight, std::move(regions));
}

RenderGraph::TextureId ShadowPass::addCascades(
    RenderGraph& graph,
    const FrameData& frame,
    const ViewData& view,
    int screenHeight,
    std::vector<ShadowCascade>& cascades
)
{
    cascades.clear();
    const auto sun = std::ranges::find_if(frame.lights, [](const LightData& light) {
        return light.sun && light.shadows != ShadowMode::None;
    });
    if (frame.shadows.enabled && sun != frame.lights.end()) {
        std::vector<Bounds> terrains;
        for (std::size_t i = 0; i < frame.terrains.size(); ++i) {
            if (frame.terrains[i].castShadows) {
                terrains.push_back(m_terrains.worldBounds(frame, i));
            }
        }
        cascades = fitShadowCascades(view.camera, -sun->direction, frame.shadows, frame.drawItems, terrains);
    }
    // Один каскад - вся карта, больше - 2 x 2 (shadows.glsl, cascadeRect).
    const int columns = cascades.size() > 1 ? kShadowCascadeColumns : 1;
    std::vector<Region> regions;
    for (std::size_t i = 0; i < cascades.size(); ++i) {
        regions.push_back(
            {cascades[i].viewProjection, cellOf(static_cast<int>(i), columns, frame.shadows.cascadeSize)}
        );
    }

    return addMap(
        graph,
        frame,
        "shadow cascades",
        frame.shadows.cascadeSize * columns,
        screenHeight,
        std::move(regions)
    );
}

RenderGraph::TextureId ShadowPass::addMap(
    RenderGraph& graph,
    const FrameData& frame,
    const char* name,
    int size,
    int screenHeight,
    std::vector<Region> regions
)
{
    const int side = regions.empty() ? 1 : size;
    const RenderGraph::TextureId map = graph.create({
        .width = side,
        .height = side,
        .format = kFormat,
        .usage = rhi::kDepthTarget | rhi::kSampled,
    });
    // Кто в какую карту попадает - сейчас, в record остаётся только рисовать.
    // Сначала сплошные (один конвейер на всех), за ними с альфа-тестом.
    std::vector<Casters> casters(regions.size());
    for (std::size_t i = 0; i < regions.size(); ++i) {
        const Frustum frustum = frustumFromMatrix(regions[i].viewProjection);
        const float texel = orthographicTexel(regions[i].viewProjection, regions[i].viewport.width);
        std::vector<const DrawItem*> solid;
        std::vector<const DrawItem*> tested;
        for (const DrawItem& item : frame.drawItems) {
            const FrameMaterial& material = frame.materials[item.material];
            const bool opaque = !blendsOver(material.data->blend);
            if (!item.castShadows || !opaque || !intersects(frustum, item.bounds)) {
                continue;
            }
            // Меньше текселя карты тень не видна: каскад её не рисует.
            if (texel > 0.0f && glm::length(item.bounds.max - item.bounds.min) < texel * kMinCasterTexels) {
                continue;
            }
            const FrameOverrides* overrides = item.overrides != DrawItem::kNoOverrides
                                                  ? &frame.overrides[item.overrides]
                                                  : nullptr;
            (alphaTested(material, overrides) ? tested : solid).push_back(&item);
        }
        casters[i] = {.solid = batchDraws(solid, BatchBy::Shape), .tested = batchDraws(tested, BatchBy::Surface)};
    }
    graph.addPass({
        .name = name,
        .depth = RenderGraph::Target{map, rhi::LoadOp::Clear},
        .record = [this, &frame, screenHeight, regions = std::move(regions), casters = std::move(casters)](
                      rhi::CommandList& commands,
                      const RenderGraph&
                  ) {
            // Уровни ландшафта - по главной камере: тень совпадает с землёй,
            // которую видно.
            const CameraData lodCamera = frame.views.empty() ? CameraData{} : frame.views.front().camera;
            for (std::size_t i = 0; i < regions.size(); ++i) {
                if (casters[i].solid.batches.empty() && casters[i].tested.batches.empty() && frame.terrains.empty()) {
                    continue;
                }
                commands.setViewport(regions[i].viewport);
                const UniformSlice view = m_context.uniforms.push(
                    ViewUniforms{.viewProjection = regions[i].viewProjection}
                );
                m_bound = nullptr;
                m_boundSkin.reset();
                {
                    const GpuZone zone(commands, m_context.gpuZones, "shadow meshes");
                    drawCasters(commands, casters[i].solid, false, view, frame);
                    drawCasters(commands, casters[i].tested, true, view, frame);
                }
                const GpuZone zone(commands, m_context.gpuZones, "shadow terrain");
                m_terrains.draw(
                    commands,
                    frame,
                    {
                        .frustum = frustumFromMatrix(regions[i].viewProjection),
                        .lodCamera = lodCamera.position,
                        .lodView =
                            {.projection = lodCamera.projection, .screenHeight = static_cast<float>(screenHeight)},
                        .shadowCasters = true,
                    },
                    MaterialPass::ShadowDepth,
                    rhi::Format::None,
                    kFormat,
                    EngineResources{.view = view}
                );
            }
        },
    });

    return map;
}

void ShadowPass::drawCasters(
    rhi::CommandList& commands,
    const DrawBatches& casters,
    bool tested,
    const UniformSlice& view,
    const FrameData& frame
)
{
    const BufferSlice instances = casters.instances.empty()
                                      ? BufferSlice{}
                                      : m_context.vertices.push(std::as_bytes(std::span(casters.instances)));
    for (const DrawBatch& batch : casters.batches) {
        const DrawItem& item = *batch.item;
        const bool grouped = batch.instanceCount > 0;
        const bool skinned = item.skinCount > 0;
        const MeshVertices vertices = grouped ? MeshVertices::Instanced : meshVerticesOf(item);
        const FrameMaterial& material = frame.materials[item.material];
        const FrameOverrides* overrides = item.overrides != DrawItem::kNoOverrides ? &frame.overrides[item.overrides]
                                                                                   : nullptr;
        const rhi::Pipeline* pipeline = tested ? m_context.pipelines.get(
                                                     material,
                                                     meshPass(MaterialPass::ShadowDepth, vertices),
                                                     rhi::Format::None,
                                                     kFormat
                                                 )
                                               : nullptr;
        // Вариант глубины бэкенд не собрал - тень сплошная, как у остальных.
        const rhi::Pipeline* solid = vertices == MeshVertices::Instanced ? m_instancedPipeline.get()
                                     : skinned                           ? m_skinnedPipeline.get()
                                                                         : m_pipeline.get();
        if (!pipeline) {
            pipeline = solid;
        }
        if (pipeline != m_bound) {
            commands.bindPipeline(*pipeline);
            setUniforms(commands, kViewBlock, view);
            m_bound = pipeline;
        }
        if (pipeline != solid) {
            bindMaterial(commands, m_context, *pipeline->desc().shader, material, overrides);
        }
        if (grouped) {
            setUniforms(commands, kObjectBlock, m_context.uniforms.push(batchObjectUniforms(item)));
            drawItemInstances(
                commands,
                m_context.meshes,
                item,
                *instances.buffer,
                instances.offset + batch.firstInstance * sizeof(MeshInstance),
                batch.instanceCount
            );
            continue;
        }
        if (skinned && item.skinOffset != m_boundSkin) {
            setUniforms(commands, kSkinBlock, pushSkinUniforms(m_context.uniforms, frame, item));
            m_boundSkin = item.skinOffset;
        }
        setUniforms(commands, kObjectBlock, m_context.uniforms.push(objectUniforms(frame, item, item.world)));
        drawItem(commands, m_context.meshes, item);
    }
}

} // namespace yqlora
