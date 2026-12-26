#include "yqlora/render/BloomPass.hpp"

#include "yqlora/render/DownsamplePass.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace yqlora {

namespace {

constexpr std::uint32_t kFullscreenTriangleVertices = 3;
constexpr rhi::BindingSlot kFirstTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondTexture{kMaterialSet, 1};

// Повторяет блок Threshold в engine/shaders/post/downsample.frag.
struct alignas(16) ThresholdUniforms {
    float threshold = 0.0f;
    float knee = 0.0f;
};

const UniformLayout kThresholdBlock{
    "Threshold",
    {kMaterialSet, 1},
    sizeof(ThresholdUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ThresholdUniforms, threshold),
        YQLORA_UNIFORM_MEMBER(ThresholdUniforms, knee),
    },
};

// Повторяет блок Upsample в engine/shaders/post/upsample.frag.
struct alignas(16) UpsampleUniforms {
    float scatter = 0.0f;
};

const UniformLayout kUpsampleBlock{
    "Upsample",
    {kMaterialSet, 2},
    sizeof(UpsampleUniforms),
    {
        YQLORA_UNIFORM_MEMBER(UpsampleUniforms, scatter),
    },
};

const UniformLayout* const kThresholdLayouts[] = {&kThresholdBlock};
const UniformLayout* const kUpsampleLayouts[] = {&kUpsampleBlock};

rhi::TextureDesc levelDesc(int width, int height)
{
    return {
        .width = std::max(1, width),
        .height = std::max(1, height),
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
}

} // namespace

BloomPass::BloomPass(const RenderContext& context, const DownsamplePass& downsample)
    : m_context(context)
    , m_downsample(downsample)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
    const auto program = [&](std::string_view name, std::span<const UniformLayout* const> layouts) {
        Program result;
        result.shader = context.device.createShader(engineProgram(name, layouts));
        result.pipeline = context.device.createPipeline({
            .shader = result.shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .cull = rhi::CullMode::None,
            .colorFormat = kHdrColorFormat,
            .depthFormat = rhi::Format::None,
        });

        return result;
    };
    m_prefilter = program(programs::kBloomPrefilter, kThresholdLayouts);
    m_upsample = program(programs::kUpsample, kUpsampleLayouts);
}

BloomPass::~BloomPass() = default;

RenderGraph::TextureId BloomPass::addTo(RenderGraph& graph, RenderGraph::TextureId hdr, const Bloom& settings) const
{
    // Первый уровень: с порогом - свой шейдер, без него - обычное уменьшение.
    RenderGraph::TextureId first = 0;
    if (settings.threshold > 0.0f) {
        const rhi::TextureDesc& frame = graph.desc(hdr);
        first = graph.create(levelDesc(frame.width / 2, frame.height / 2));
        const UniformSlice threshold = m_context.uniforms.push(
            ThresholdUniforms{.threshold = settings.threshold, .knee = std::clamp(settings.knee, 0.0f, 1.0f)}
        );
        graph.addPass({
            .name = "bloom prefilter",
            .color = {first, rhi::LoadOp::Load},
            .reads = {hdr},
            .record = [this, hdr, threshold](rhi::CommandList& commands, const RenderGraph& passes) {
                commands.bindPipeline(*m_prefilter.pipeline);
                commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(hdr), *m_sampler);
                setUniforms(commands, kThresholdBlock, threshold);
                commands.draw(kFullscreenTriangleVertices);
            },
        });
    } else {
        const std::vector<RenderGraph::TextureId> half = m_downsample.addTo(graph, hdr, 1);
        if (half.empty()) {
            return hdr;
        }
        first = half.front();
    }
    std::vector<RenderGraph::TextureId> levels{first};
    const std::vector<RenderGraph::TextureId> rest = m_downsample.addTo(graph, first, kMaxLevels - 1);
    levels.insert(levels.end(), rest.begin(), rest.end());

    // Снизу вверх: уровень i получает растянутый уровень i + 1.
    const UniformSlice upsample = m_context.uniforms.push(
        UpsampleUniforms{.scatter = std::clamp(settings.scatter, 0.0f, 1.0f)}
    );
    RenderGraph::TextureId low = levels.back();
    for (std::size_t i = levels.size() - 1; i-- > 0;) {
        const RenderGraph::TextureId high = levels[i];
        const rhi::TextureDesc& size = graph.desc(high);
        const RenderGraph::TextureId result = graph.create(levelDesc(size.width, size.height));
        graph.addPass({
            .name = "bloom upsample " + std::to_string(i),
            .color = {result, rhi::LoadOp::Load},
            .reads = {high, low},
            .record = [this, high, low, upsample](rhi::CommandList& commands, const RenderGraph& passes) {
                commands.bindPipeline(*m_upsample.pipeline);
                commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(high), *m_sampler);
                commands.setTexture(kSecondTexture.set, kSecondTexture.binding, passes.texture(low), *m_sampler);
                setUniforms(commands, kUpsampleBlock, upsample);
                commands.draw(kFullscreenTriangleVertices);
            },
        });
        low = result;
    }

    return low;
}

} // namespace yqlora
