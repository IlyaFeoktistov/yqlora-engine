#include "yqlora/render/OutputPass.hpp"

#include "yqlora/render/ColorGrading.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/GpuTexture.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kHdrTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kBloomTexture{kMaterialSet, 1};
constexpr rhi::BindingSlot kFlareTexture{kMaterialSet, 3};
constexpr rhi::BindingSlot kShaftsTexture{kMaterialSet, 4};
constexpr rhi::BindingSlot kDirtTexture{kMaterialSet, 5};
constexpr rhi::BindingSlot kStarburstTexture{kMaterialSet, 6};
constexpr rhi::BindingSlot kGradingTexture{kMaterialSet, 7};
// Без текстуры эффекта на её место встаёт чёрная: шейдер один.
const FrameTexture kBlack{.fallback = DefaultTexture::Black};

// Повторяет блок Output в engine/shaders/output.frag.
struct alignas(16) OutputUniforms {
    Vec3 bloomTint{1.0f};
    float bloomIntensity = 0.0f;
    int bloomAdditive = 0;
    float dirtIntensity = 0.0f;
    Vec2 starburstRotation{1.0f, 0.0f};
    float aspect = 1.0f;
};

const UniformLayout kOutputBlock{
    "Output",
    {kMaterialSet, 2},
    sizeof(OutputUniforms),
    {
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomTint),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomIntensity),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, bloomAdditive),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, dirtIntensity),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, starburstRotation),
        YQLORA_UNIFORM_MEMBER(OutputUniforms, aspect),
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
    , m_identityLut(context.device)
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
    const OutputEffects& effects
) const
{
    const rhi::Pipeline& pipeline = *m_variants.at(static_cast<std::size_t>(toneMapping)).pipeline;
    const rhi::TextureDesc& frame = graph.desc(hdr);
    OutputUniforms values{
        .dirtIntensity = effects.dirt ? effects.dirtIntensity : 0.0f,
        .starburstRotation = Vec2(std::cos(effects.starburstAngle), std::sin(effects.starburstAngle)),
        .aspect = static_cast<float>(frame.width) / static_cast<float>(std::max(frame.height, 1)),
    };
    // Без свечения на его место встаёт сам кадр с силой 0.
    RenderGraph::TextureId bloomTexture = hdr;
    std::vector<RenderGraph::TextureId> reads{hdr};
    if (effects.bloom) {
        bloomTexture = effects.bloom->texture;
        values.bloomTint = math::srgbToLinear(effects.bloom->settings.tint);
        values.bloomIntensity = effects.bloom->settings.intensity;
        values.bloomAdditive = effects.bloom->settings.threshold > 0.0f ? 1 : 0;
    }
    for (const auto& id : {std::optional(bloomTexture), effects.flare, effects.shafts}) {
        if (id && *id != hdr) {
            reads.push_back(*id);
        }
    }
    const UniformSlice uniforms = m_context.uniforms.push(values);
    const FrameTexture& dirt = effects.dirt ? *effects.dirt : kBlack;
    const FrameTexture& starburst = effects.starburst ? *effects.starburst : kBlack;
    graph.addPass({
        .name = "output",
        // Весь кадр перезаписывается, стирать незачем.
        .color = {target, rhi::LoadOp::Load},
        .reads = std::move(reads),
        .record = [this,
                   hdr,
                   bloomTexture,
                   flare = effects.flare,
                   shafts = effects.shafts,
                   dirt,
                   starburst,
                   grading = effects.gradingLut ? effects.gradingLut : &m_identityLut.identity(),
                   uniforms,
                   &pipeline](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(pipeline);
            const auto bind = [&](rhi::BindingSlot slot, const rhi::Texture& texture, const rhi::Sampler& sampler) {
                commands.setTexture(slot.set, slot.binding, texture, sampler);
            };
            const auto effect = [&](const std::optional<RenderGraph::TextureId>& id) -> const rhi::Texture& {
                return id ? passes.texture(*id) : m_context.textures.texture(kBlack);
            };
            bind(kHdrTexture, passes.texture(hdr), *m_sampler);
            bind(kBloomTexture, passes.texture(bloomTexture), *m_bloomSampler);
            bind(kFlareTexture, effect(flare), *m_bloomSampler);
            bind(kShaftsTexture, effect(shafts), *m_bloomSampler);
            bind(kDirtTexture, m_context.textures.texture(dirt), *m_bloomSampler);
            bind(kStarburstTexture, m_context.textures.texture(starburst), *m_bloomSampler);
            bind(kGradingTexture, *grading, *m_bloomSampler);
            setUniforms(commands, kOutputBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
}

} // namespace yqlora
