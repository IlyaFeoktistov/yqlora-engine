#include "yqlora/render/TerrainLayerAtlas.hpp"

#include "yqlora/core/StableHash.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/GpuTexture.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace yqlora {

namespace {

// Слоёв сразу и предел: массивы растут вдвое, пока слоёв больше.
constexpr int kInitialLayers = 4;
constexpr int kMaxLayers = 64;
// Текстура, которую запекает программа слоя (terrain/layer.frag).
constexpr std::uint32_t kSourceSet = 2;
constexpr std::uint32_t kSourceBinding = 0;

std::uint64_t contentKey(const FrameTerrainLayer& layer)
{
    std::uint64_t key = layer.revision;
    for (const FrameTexture* texture : {&layer.albedo, &layer.normal, &layer.mask}) {
        key = mixHash(mixHash(key, texture->id), texture->revision);
    }

    return key;
}

} // namespace

TerrainLayerAtlas::TerrainLayerAtlas(const RenderContext& context)
    : m_context(context)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Repeat, .mipmaps = true})
      )
    , m_albedoBake(context, programs::kTerrainLayer, kAlbedoFormat)
    , m_normalBake(context, programs::kTerrainLayer, kNormalFormat)
    , m_maskBake(context, programs::kTerrainLayer, kMaskFormat)
    , m_none(makeArrays(1, 1))
{
}

TerrainLayerAtlas::~TerrainLayerAtlas() = default;

TerrainLayerAtlas::Arrays TerrainLayerAtlas::makeArrays(int size, int layers) const
{
    const auto make = [&](rhi::Format format) {
        return m_context.device.createTexture({
            .width = size,
            .height = size,
            .format = format,
            .usage = rhi::kColorTarget | rhi::kSampled,
            .mipmaps = size > 1,
            .array = true,
            .depth = layers,
        });
    };

    return {make(kAlbedoFormat), make(kNormalFormat), make(kMaskFormat)};
}

int TerrainLayerAtlas::takeLayer(ResourceId id, std::vector<ResourceId>& dirty)
{
    std::vector<bool> taken(static_cast<std::size_t>(m_layers), false);
    for (const auto& [layer, entry] : m_entries) {
        taken[static_cast<std::size_t>(entry.layer)] = true;
    }
    if (const auto free = std::ranges::find(taken, false); free != taken.end()) {
        return static_cast<int>(free - taken.begin());
    }
    // Свободных нет: слой, который давно не нужен.
    auto oldest = m_entries.end();
    for (auto it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (m_frame - it->second.lastUsedFrame > kUnusedFramesToKeep
            && (oldest == m_entries.end() || it->second.lastUsedFrame < oldest->second.lastUsedFrame)) {
            oldest = it;
        }
    }
    if (oldest != m_entries.end()) {
        const int layer = oldest->second.layer;
        m_entries.erase(oldest);

        return layer;
    }
    if (m_layers >= kMaxLayers) {
        return -1;
    }
    // Массивы растут: прежние слои пропадают, все слои запекаются заново.
    const int grown = m_layers == 0 ? kInitialLayers : std::min(m_layers * 2, kMaxLayers);
    m_arrays = makeArrays(kLayerSize, grown);
    for (const auto& [layer, entry] : m_entries) {
        if (layer != id && std::ranges::find(dirty, layer) == dirty.end()) {
            dirty.push_back(layer);
        }
    }
    const int layer = m_layers;
    m_layers = grown;

    return layer;
}

int TerrainLayerAtlas::layerOf(ResourceId id) const
{
    const auto found = m_entries.find(id);

    return found != m_entries.end() ? found->second.layer : -1;
}

TerrainLayerAtlas::Frame TerrainLayerAtlas::addTo(RenderGraph& graph, const FrameData& frame)
{
    ++m_frame;
    std::map<ResourceId, const FrameTerrainLayer*> layers;
    for (const TerrainDrawItem& terrain : frame.terrains) {
        for (const FrameTerrainLayer& layer : terrain.layers) {
            if (layer.id != 0) {
                layers.emplace(layer.id, &layer);
            }
        }
    }
    if (layers.empty()) {
        return {
            .albedo = graph.import(*m_none.albedo),
            .normal = graph.import(*m_none.normal),
            .mask = graph.import(*m_none.mask),
        };
    }

    std::vector<ResourceId> dirty;
    for (const auto& [id, layer] : layers) {
        const std::uint64_t key = contentKey(*layer);
        auto found = m_entries.find(id);
        if (found == m_entries.end()) {
            const int slot = takeLayer(id, dirty);
            if (slot < 0) {
                continue;
            }
            found = m_entries.emplace(id, Entry{.key = key, .layer = slot}).first;
            dirty.push_back(id);
        } else if (found->second.key != key) {
            found->second.key = key;
            dirty.push_back(id);
        }
        found->second.lastUsedFrame = m_frame;
    }

    const Frame result{
        .albedo = graph.import(*m_arrays.albedo, rhi::ResourceState::ShaderRead),
        .normal = graph.import(*m_arrays.normal, rhi::ResourceState::ShaderRead),
        .mask = graph.import(*m_arrays.mask, rhi::ResourceState::ShaderRead),
    };
    for (const ResourceId id : dirty) {
        const auto entry = m_entries.find(id);
        const auto layer = layers.find(id);
        if (entry == m_entries.end() || layer == layers.end()) {
            continue;
        }
        const std::array<std::tuple<RenderGraph::TextureId, const FullscreenProgram*, FrameTexture>, 3> bakes{{
            {result.albedo, &m_albedoBake, layer->second->albedo},
            {result.normal, &m_normalBake, layer->second->normal},
            {result.mask, &m_maskBake, layer->second->mask},
        }};
        for (const auto& [target, program, texture] : bakes) {
            graph.addPass({
                .name = "terrain layer bake",
                .color = {target, rhi::LoadOp::Load, entry->second.layer},
                .record = [this, program, texture](rhi::CommandList& commands, const RenderGraph&) {
                    commands.bindPipeline(*program->pipeline);
                    commands.setTexture(
                        kSourceSet,
                        kSourceBinding,
                        m_context.textures.texture(texture),
                        m_context.textures.sampler(texture)
                    );
                    commands.draw(kFullscreenTriangleVertices);
                },
            });
        }
        ++m_bakes;
    }
    if (!dirty.empty()) {
        for (const RenderGraph::TextureId target : {result.albedo, result.normal, result.mask}) {
            graph.addPass({.name = "terrain layer mipmaps", .color = {target}, .generateMipmaps = true});
        }
    }

    return result;
}

} // namespace yqlora
