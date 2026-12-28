#include "yqlora/render/DecalAtlas.hpp"

#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace yqlora {

namespace {

// Слоёв сразу и предел: массивы растут вдвое, пока материалов больше.
constexpr int kInitialLayers = 4;
constexpr int kMaxLayers = 64;

// Слой массива по его каналу; повторяет YQLORA_DECAL_*_LAYER в decal.glsl.
enum class BakeLayer : int {
    Color = 0,
    Surface = 1,
    Emission = 2,
};

// Постоянные splitmix64 (Steele, Lea, Flood, 2014).
constexpr std::uint64_t kSplitMixIncrement = 0x9E3779B97F4A7C15ULL;
constexpr std::uint64_t kSplitMixFirst = 0xBF58476D1CE4E5B9ULL;
constexpr std::uint64_t kSplitMixSecond = 0x94D049BB133111EBULL;
constexpr unsigned kSplitMixShifts[] = {30U, 27U, 31U};

// Перемешивание splitmix64: ключ меняется от любого из чисел.
std::uint64_t mixKey(std::uint64_t seed, std::uint64_t value)
{
    std::uint64_t z = seed + value + kSplitMixIncrement;
    z = (z ^ (z >> kSplitMixShifts[0])) * kSplitMixFirst;
    z = (z ^ (z >> kSplitMixShifts[1])) * kSplitMixSecond;

    return z ^ (z >> kSplitMixShifts[2]);
}

std::uint64_t contentKey(const FrameMaterial& material)
{
    std::uint64_t key = mixKey(material.revision, material.shaderId);
    key = mixKey(key, material.shaderRevision);
    for (const FrameTexture& texture : material.textures) {
        key = mixKey(mixKey(key, texture.id), texture.revision);
    }

    return key;
}

// Число материала декали: без поля - fallback.
float decalNumber(const FrameMaterial& material, std::string_view field, float fallback)
{
    return materialNumber(material, nullptr, field).value_or(fallback);
}

} // namespace

DecalAtlas::DecalAtlas(const RenderContext& context)
    : m_context(context)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = true})
      )
    , m_none(makeArrays(1, 1))
{
}

DecalAtlas::~DecalAtlas() = default;

DecalAtlas::Arrays DecalAtlas::makeArrays(int size, int layers) const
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

    return {make(kColorFormat), make(kSurfaceFormat), make(kEmissionFormat)};
}

int DecalAtlas::takeLayer(ResourceId id, std::vector<ResourceId>& dirty)
{
    std::vector<bool> taken(static_cast<std::size_t>(m_layers), false);
    for (const auto& [material, entry] : m_entries) {
        taken[static_cast<std::size_t>(entry.layer)] = true;
    }
    if (const auto free = std::ranges::find(taken, false); free != taken.end()) {
        return static_cast<int>(free - taken.begin());
    }
    // Свободных нет: слой материала, который давно не нужен.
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
    // Массивы растут: прежние слои пропадают, все материалы запекаются заново.
    const int grown = m_layers == 0 ? kInitialLayers : std::min(m_layers * 2, kMaxLayers);
    m_arrays = makeArrays(kLayerSize, grown);
    for (const auto& [material, entry] : m_entries) {
        if (material != id && std::ranges::find(dirty, material) == dirty.end()) {
            dirty.push_back(material);
        }
    }
    const int layer = m_layers;
    m_layers = grown;

    return layer;
}

DecalAtlas::Frame DecalAtlas::addTo(RenderGraph& graph, const FrameData& frame)
{
    ++m_frame;
    DecalsUniforms values;
    if (frame.decals.empty()) {
        return {
            .uniforms = m_context.uniforms.push(values),
            .color = graph.import(*m_none.color),
            .surface = graph.import(*m_none.surface),
            .emission = graph.import(*m_none.emission),
        };
    }

    // Материалы кадра: новые и сменившиеся - на запекание.
    std::vector<ResourceId> dirty;
    std::map<ResourceId, std::size_t> materials;
    for (const DecalData& decal : frame.decals) {
        materials.emplace(frame.materials[decal.material].id, decal.material);
    }
    for (const auto& [id, index] : materials) {
        const std::uint64_t key = contentKey(frame.materials[index]);
        auto found = m_entries.find(id);
        if (found == m_entries.end()) {
            const int layer = takeLayer(id, dirty);
            if (layer < 0) {
                continue;
            }
            found = m_entries.emplace(id, Entry{.key = key, .layer = layer}).first;
            dirty.push_back(id);
        } else if (found->second.key != key) {
            found->second.key = key;
            dirty.push_back(id);
        }
        found->second.lastUsedFrame = m_frame;
    }

    const RenderGraph::TextureId color = graph.import(*m_arrays.color, rhi::ResourceState::ShaderRead);
    const RenderGraph::TextureId surface = graph.import(*m_arrays.surface, rhi::ResourceState::ShaderRead);
    const RenderGraph::TextureId emission = graph.import(*m_arrays.emission, rhi::ResourceState::ShaderRead);
    const std::array<std::pair<RenderGraph::TextureId, BakeLayer>, 3> targets{{
        {color, BakeLayer::Color},
        {surface, BakeLayer::Surface},
        {emission, BakeLayer::Emission},
    }};
    for (const ResourceId id : dirty) {
        const auto entry = m_entries.find(id);
        const auto material = materials.find(id);
        if (entry == m_entries.end() || material == materials.end()) {
            continue;
        }
        const FrameMaterial* baked = &frame.materials[material->second];
        for (const auto& [target, layer] : targets) {
            const rhi::Format format = graph.desc(target).format;
            const UniformSlice bake = m_context.uniforms.push(DecalBakeUniforms{.layer = static_cast<int>(layer)});
            graph.addPass({
                .name = "decal bake",
                .color = {target, rhi::LoadOp::Load, entry->second.layer},
                .record = [this, baked, format, bake](rhi::CommandList& commands, const RenderGraph&) {
                    const rhi::Pipeline* pipeline = m_context.pipelines
                                                        .get(*baked, MaterialPass::Decal, format, rhi::Format::None);
                    if (!pipeline) {
                        return;
                    }
                    commands.bindPipeline(*pipeline);
                    const rhi::Shader& shader = *pipeline->desc().shader;
                    bindMaterial(commands, m_context, shader, *baked, nullptr, [](std::string_view) {
                    });
                    if (shader.findBinding(kDecalBakeBlock.slot)) {
                        setUniforms(commands, kDecalBakeBlock, bake);
                    }
                    commands.draw(kFullscreenTriangleVertices);
                },
            });
        }
        ++m_bakes;
    }
    if (!dirty.empty()) {
        for (const auto& [target, layer] : targets) {
            graph.addPass({.name = "decal mipmaps", .color = {target}, .generateMipmaps = true});
        }
    }

    for (std::size_t i = 0; i < frame.decals.size(); ++i) {
        const DecalData& decal = frame.decals[i];
        const FrameMaterial& material = frame.materials[decal.material];
        const auto entry = m_entries.find(material.id);
        // Слоя не хватило: декаль не видна.
        const float opacity = entry != m_entries.end() ? decal.opacity : 0.0f;
        values.decals[i] = {
            .worldToDecal = decal.worldToDecal,
            .params = Vec4(
                opacity,
                decal.angleFade,
                entry != m_entries.end() ? static_cast<float>(entry->second.layer) : 0.0f,
                std::max(decalNumber(material, "emissionIntensity", 0.0f), 0.0f)
            ),
            .affects = Vec4(
                decalNumber(material, "affectsColor", 1.0f),
                decalNumber(material, "affectsNormal", 1.0f),
                decalNumber(material, "affectsRoughness", 1.0f),
                decalNumber(material, "affectsMetallic", 1.0f)
            ),
        };
    }

    return {.uniforms = m_context.uniforms.push(values), .color = color, .surface = surface, .emission = emission};
}

} // namespace yqlora
