#include "yqlora/render/LookPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kSourceSlot{kMaterialSet, 0};

// Повторяет блок Look в engine/shaders/post/look.frag.
struct alignas(16) LookUniforms {
    Vec3 vignetteColor{0.0f};
    float vignetteIntensity = 0.0f;
    float vignetteSmoothness = 1.0f;
    float vignetteRoundness = 1.0f;
    float grainIntensity = 0.0f;
    float grainSize = 1.0f;
    float grainResponse = 0.0f;
    float grainSeed = 0.0f;
    float chromaticIntensity = 0.0f;
    float distortionIntensity = 0.0f;
    float distortionScale = 1.0f;
    float aspect = 1.0f;
    float posterizeIntensity = 0.0f;
    float posterizeBands = 0.0f;
    int posterizeLinear = 0;
    int pixelSize = 1;
};

const UniformLayout kLookBlock{
    "Look",
    {kMaterialSet, 1},
    sizeof(LookUniforms),
    {
        YQLORA_UNIFORM_MEMBER(LookUniforms, vignetteColor),
        YQLORA_UNIFORM_MEMBER(LookUniforms, vignetteIntensity),
        YQLORA_UNIFORM_MEMBER(LookUniforms, vignetteSmoothness),
        YQLORA_UNIFORM_MEMBER(LookUniforms, vignetteRoundness),
        YQLORA_UNIFORM_MEMBER(LookUniforms, grainIntensity),
        YQLORA_UNIFORM_MEMBER(LookUniforms, grainSize),
        YQLORA_UNIFORM_MEMBER(LookUniforms, grainResponse),
        YQLORA_UNIFORM_MEMBER(LookUniforms, grainSeed),
        YQLORA_UNIFORM_MEMBER(LookUniforms, chromaticIntensity),
        YQLORA_UNIFORM_MEMBER(LookUniforms, distortionIntensity),
        YQLORA_UNIFORM_MEMBER(LookUniforms, distortionScale),
        YQLORA_UNIFORM_MEMBER(LookUniforms, aspect),
        YQLORA_UNIFORM_MEMBER(LookUniforms, posterizeIntensity),
        YQLORA_UNIFORM_MEMBER(LookUniforms, posterizeBands),
        YQLORA_UNIFORM_MEMBER(LookUniforms, posterizeLinear),
        YQLORA_UNIFORM_MEMBER(LookUniforms, pixelSize),
    },
};

const UniformLayout* const kLookLayouts[] = {&kLookBlock};

// Наименьшие размер зерна и увеличение: делить на ноль шейдеру нельзя.
constexpr float kMinGrainSize = 0.1f;
constexpr float kMinDistortionScale = 0.1f;

} // namespace

LookPass::LookPass(const RenderContext& context)
    : m_context(context)
    , m_program(context, programs::kLook, kOutputColorFormat, kLookLayouts)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

LookPass::~LookPass() = default;

bool LookPass::needed(const PostProcessEffects& effects)
{
    return effects.vignette.enabled || effects.filmGrain.enabled || effects.chromaticAberration.enabled
           || effects.lensDistortion.enabled || effects.posterize.enabled || effects.pixelate.enabled;
}

void LookPass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId source,
    RenderGraph::TextureId target,
    const PostProcessEffects& effects,
    float time
) const
{
    const rhi::TextureDesc& frame = graph.desc(target);
    LookUniforms values{.aspect = static_cast<float>(frame.width) / static_cast<float>(std::max(frame.height, 1))};
    if (effects.vignette.enabled) {
        values.vignetteColor = effects.vignette.color;
        values.vignetteIntensity = std::clamp(effects.vignette.intensity, 0.0f, 1.0f);
        values.vignetteSmoothness = std::max(effects.vignette.smoothness, 0.0f);
        values.vignetteRoundness = std::clamp(effects.vignette.roundness, 0.0f, 1.0f);
    }
    if (effects.filmGrain.enabled) {
        values.grainIntensity = std::clamp(effects.filmGrain.intensity, 0.0f, 1.0f);
        values.grainSize = std::max(effects.filmGrain.size, kMinGrainSize);
        values.grainResponse = std::clamp(effects.filmGrain.response, 0.0f, 1.0f);
        values.grainSeed = time - std::floor(time);
    }
    if (effects.chromaticAberration.enabled) {
        values.chromaticIntensity = std::clamp(effects.chromaticAberration.intensity, 0.0f, 1.0f);
    }
    if (effects.lensDistortion.enabled) {
        values.distortionIntensity = std::clamp(effects.lensDistortion.intensity, -1.0f, 1.0f);
        values.distortionScale = std::max(effects.lensDistortion.scale, kMinDistortionScale);
    }
    if (effects.posterize.enabled) {
        values.posterizeIntensity = std::clamp(effects.posterize.intensity, 0.0f, 1.0f);
        values.posterizeBands = static_cast<float>(
            std::clamp(effects.posterize.bands, kMinPosterizeBands, kMaxPosterizeBands)
        );
        values.posterizeLinear = effects.posterize.colorSpace == PosterizeSpace::LinearLight ? 1 : 0;
    }
    if (effects.pixelate.enabled) {
        values.pixelSize = std::clamp(effects.pixelate.size, 1, kMaxPixelSize);
    }
    const UniformSlice uniforms = m_context.uniforms.push(values);
    graph.addPass({
        .name = "look",
        .color = {target, rhi::LoadOp::Load},
        .reads = {source},
        .record = [this, source, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_program.pipeline);
            commands.setTexture(kSourceSlot.set, kSourceSlot.binding, passes.texture(source), *m_sampler);
            setUniforms(commands, kLookBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
}

} // namespace yqlora
