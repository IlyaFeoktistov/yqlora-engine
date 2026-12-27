#include "yqlora/render/OutlineEffectPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kColorSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kDepthSlot{kMaterialSet, 1};
// Конец бледнения хоть немного дальше начала: делить на ноль шейдеру нельзя.
constexpr float kMinFadeLength = 1e-3f;

// Повторяет блок Outline в engine/shaders/post/outline.frag.
struct alignas(16) OutlineUniforms {
    Mat4 inverseProjection{1.0f};
    Vec3 color{0.0f};
    float intensity = 0.0f;
    float depthThreshold = 0.0f;
    float normalCosine = 0.0f;
    float fadeStart = 0.0f;
    float fadeEnd = 0.0f;
    int width = 1;
};

const UniformLayout kOutlineBlock{
    "Outline",
    {kMaterialSet, 2},
    sizeof(OutlineUniforms),
    {
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, inverseProjection),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, color),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, intensity),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, depthThreshold),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, normalCosine),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, fadeStart),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, fadeEnd),
        YQLORA_UNIFORM_MEMBER(OutlineUniforms, width),
    },
};

const UniformLayout* const kOutlineLayouts[] = {&kOutlineBlock};

} // namespace

OutlineEffectPass::OutlineEffectPass(const RenderContext& context)
    : m_context(context)
    , m_program(context, programs::kOutline, kHdrColorFormat, kOutlineLayouts)
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

OutlineEffectPass::~OutlineEffectPass() = default;

bool OutlineEffectPass::active(const Outline& settings)
{
    return settings.enabled && settings.intensity > 0.0f;
}

RenderGraph::TextureId OutlineEffectPass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId hdr,
    RenderGraph::TextureId depth,
    const ViewData& view,
    const Outline& settings
) const
{
    const float fadeStart = std::max(settings.fadeStart, 0.0f);
    const OutlineUniforms values{
        .inverseProjection = glm::inverse(view.camera.projection),
        .color = math::srgbToLinear(glm::clamp(settings.color, Vec3(0.0f), Vec3(1.0f))),
        .intensity = std::clamp(settings.intensity, 0.0f, 1.0f),
        .depthThreshold = std::max(settings.depthThreshold, 0.0f),
        .normalCosine = std::cos(glm::radians(std::clamp(settings.normalThreshold, 0.0f, 180.0f))),
        .fadeStart = fadeStart,
        .fadeEnd = std::max(settings.fadeEnd, fadeStart + kMinFadeLength),
        .width = std::clamp(settings.width, 1, kMaxOutlineWidth),
    };
    const UniformSlice uniforms = m_context.uniforms.push(values);
    const rhi::TextureDesc frame = graph.desc(hdr);
    const RenderGraph::TextureId result = graph.create({
        .width = frame.width,
        .height = frame.height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    graph.addPass({
        .name = "outline",
        .color = {result, rhi::LoadOp::Load},
        .reads = {hdr, depth},
        .record = [this, hdr, depth, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_program.pipeline);
            commands.setTexture(kColorSlot.set, kColorSlot.binding, passes.texture(hdr), *m_nearest);
            commands.setTexture(kDepthSlot.set, kDepthSlot.binding, passes.texture(depth), *m_nearest);
            setUniforms(commands, kOutlineBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return result;
}

} // namespace yqlora
