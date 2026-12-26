#include "yqlora/render/OutputPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <string>
#include <string_view>

namespace yqlora {

namespace {

// Один треугольник на весь экран: вершины строит сам шейдер по номеру вершины.
constexpr std::uint32_t kFullscreenTriangleVertices = 3;

constexpr rhi::BindingSlot kHdrTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kBloomTexture{kMaterialSet, 1};

// Повторяет блок Output в engine/shaders/output.frag.
struct alignas(16) OutputUniforms {
    Vec3 bloomTint{1.0f};
    float bloomIntensity = 0.0f;
    int bloomAdditive = 0;
};

const UniformLayout kOutputBlock{
    "Output",
    {kMaterialSet, 2},
    sizeof(OutputUniforms),
    {
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomTint),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomIntensity),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomAdditive),
    },
};

const UniformLayout* const kOutputLayouts[] = {&kOutputBlock};

} // namespace

OutputPass::OutputPass(const RenderContext& context)
    : m_context(context)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    // Свечение меньше кадра и читается между текселями.
    , m_bloomSampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
    for (std::size_t i = 0; i < std::size(EnumNames<ToneMapping>::names); ++i) {
        Variant variant;
        variant.shader = context.device.createShader(
            engineProgram(programs::output(static_cast<ToneMapping>(i)), kOutputLayouts)
        );
        variant.pipeline = context.device.createPipeline({
            .shader = variant.shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .cull = rhi::CullMode::None,
            .colorFormat = kOutputColorFormat,
            .depthFormat = rhi::Format::None,
        });
        m_variants.push_back(std::move(variant));
    }
}

OutputPass::~OutputPass() = default;

void OutputPass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId hdr,
    RenderGraph::TextureId target,
    ToneMapping toneMapping,
    const std::optional<OutputBloom>& bloom
) const
{
    const rhi::Pipeline& pipeline = *m_variants.at(static_cast<std::size_t>(toneMapping)).pipeline;
    OutputUniforms values;
    // Без свечения на его место встаёт сам кадр с силой 0: шейдер один.
    RenderGraph::TextureId bloomTexture = hdr;
    std::vector<RenderGraph::TextureId> reads{hdr};
    if (bloom) {
        bloomTexture = bloom->texture;
        reads.push_back(bloom->texture);
        values = {
            .bloomTint = math::srgbToLinear(bloom->settings.tint),
            .bloomIntensity = bloom->settings.intensity,
            .bloomAdditive = bloom->settings.threshold > 0.0f ? 1 : 0,
        };
    }
    const UniformSlice uniforms = m_context.uniforms.push(values);
    graph.addPass({
        .name = "output",
        // Весь кадр перезаписывается, стирать незачем.
        .color = {target, rhi::LoadOp::Load},
        .reads = std::move(reads),
        .record =
            [this, hdr, bloomTexture, uniforms, &pipeline](rhi::CommandList& commands, const RenderGraph& passes) {
                commands.bindPipeline(pipeline);
                commands.setTexture(kHdrTexture.set, kHdrTexture.binding, passes.texture(hdr), *m_sampler);
                commands.setTexture(
                    kBloomTexture.set,
                    kBloomTexture.binding,
                    passes.texture(bloomTexture),
                    *m_bloomSampler
                );
                setUniforms(commands, kOutputBlock, uniforms);
                commands.draw(kFullscreenTriangleVertices);
            },
    });
}

} // namespace yqlora
