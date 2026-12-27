#include "yqlora/render/AmbientOcclusionPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kDepthSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kRawSlot{kMaterialSet, 1};
// Повторяет YQLORA_NO_OCCLUSION в occlusion.glsl.
const Vec4 kNoOcclusion(1.0f, 0.0f, 0.0f, 0.0f);
// Сырое затенение в половине разрешения - вдвое меньше по стороне.
constexpr int kHalfScale = 2;
// Метры: короче полоса спада не бывает, иначе вес соседа делится на ноль.
constexpr float kMinFalloffRange = 1e-4f;

// Повторяет блок Gtao в engine/shaders/post/gtao.glsl.
struct alignas(16) GtaoUniforms {
    Mat4 inverseProjection{1.0f};
    Mat4 viewToWorld{1.0f};
    Vec2 depthSize{0.0f};
    float radius = 0.0f;
    float falloffScale = 0.0f;
    float falloffBias = 0.0f;
    float pixelsPerMetre = 0.0f;
    float intensity = 1.0f;
    float noisePhase = 0.0f;
    int directions = 1;
    int steps = 1;
    int scale = 1;
};

const UniformLayout kGtaoBlock{
    "Gtao",
    {kMaterialSet, 2},
    sizeof(GtaoUniforms),
    {
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, inverseProjection),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, viewToWorld),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, depthSize),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, radius),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, falloffScale),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, falloffBias),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, pixelsPerMetre),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, intensity),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, noisePhase),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, directions),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, steps),
        YQLORA_UNIFORM_MEMBER(GtaoUniforms, scale),
    },
};

const UniformLayout* const kGtaoLayouts[] = {&kGtaoBlock};

GtaoUniforms gtaoUniforms(
    const AmbientOcclusion& settings,
    const ViewData& view,
    const ViewMotion& motion,
    bool temporalNoise,
    const rhi::TextureDesc& depth
)
{
    // Глубина нарисована с дрожанием: точки по ней - обратной к той же проекции.
    const Mat4 jittered = glm::translate(Mat4(1.0f), Vec3(motion.jitter, 0.0f)) * view.camera.projection;
    const float radius = std::clamp(settings.radius, 0.0f, kMaxAmbientOcclusionRadius);
    const float falloffRange = std::max(std::clamp(settings.falloff, 0.0f, 1.0f) * radius, kMinFalloffRange);
    const float falloffFrom = radius - falloffRange;

    return {
        .inverseProjection = glm::inverse(jittered),
        .viewToWorld = glm::inverse(view.camera.view),
        .depthSize = Vec2(static_cast<float>(depth.width), static_cast<float>(depth.height)),
        .radius = radius,
        .falloffScale = -1.0f / falloffRange,
        .falloffBias = falloffFrom / falloffRange + 1.0f,
        .pixelsPerMetre = view.camera.projection[1][1] * 0.5f * static_cast<float>(depth.height),
        .intensity = std::clamp(settings.intensity, 0.0f, kMaxAmbientOcclusionIntensity),
        .noisePhase = temporalNoise ? static_cast<float>(motion.phase) : 0.0f,
        .directions = std::clamp(settings.directions, 1, kMaxAmbientOcclusionDirections),
        .steps = std::clamp(settings.steps, 1, kMaxAmbientOcclusionSteps),
        .scale = settings.halfResolution ? kHalfScale : 1,
    };
}

} // namespace

AmbientOcclusionPass::AmbientOcclusionPass(const RenderContext& context)
    : m_context(context)
    , m_gtao(context, programs::kGtao, kAmbientOcclusionFormat, kGtaoLayouts)
    , m_denoise(context, programs::kGtaoDenoise, kAmbientOcclusionFormat, kGtaoLayouts)
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

AmbientOcclusionPass::~AmbientOcclusionPass() = default;

bool AmbientOcclusionPass::active(const AmbientOcclusion& settings)
{
    return settings.enabled && settings.intensity > 0.0f;
}

RenderGraph::TextureId AmbientOcclusionPass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId depth,
    const ViewData& view,
    const ViewMotion& motion,
    bool temporalNoise
) const
{
    const AmbientOcclusion& settings = view.postProcess.ambientOcclusion;
    const rhi::TextureDesc depthDesc = graph.desc(depth);
    const GtaoUniforms values = gtaoUniforms(settings, view, motion, temporalNoise, depthDesc);
    const UniformSlice uniforms = m_context.uniforms.push(values);
    const RenderGraph::TextureId raw = graph.create({
        .width = (depthDesc.width + values.scale - 1) / values.scale,
        .height = (depthDesc.height + values.scale - 1) / values.scale,
        .format = kAmbientOcclusionFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId result = graph.create({
        .width = depthDesc.width,
        .height = depthDesc.height,
        .format = kAmbientOcclusionFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    graph.addPass({
        .name = "gtao",
        .color = {raw, rhi::LoadOp::Load},
        .reads = {depth},
        .record = [this, depth, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_gtao.pipeline);
            commands.setTexture(kDepthSlot.set, kDepthSlot.binding, passes.texture(depth), *m_nearest);
            setUniforms(commands, kGtaoBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    graph.addPass({
        .name = "gtao denoise",
        .color = {result, rhi::LoadOp::Load},
        .reads = {depth, raw},
        .record = [this, depth, raw, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_denoise.pipeline);
            commands.setTexture(kDepthSlot.set, kDepthSlot.binding, passes.texture(depth), *m_nearest);
            commands.setTexture(kRawSlot.set, kRawSlot.binding, passes.texture(raw), *m_nearest);
            setUniforms(commands, kGtaoBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return result;
}

RenderGraph::TextureId AmbientOcclusionPass::addNone(RenderGraph& graph) const
{
    const RenderGraph::TextureId none = graph.create({
        .width = 1,
        .height = 1,
        .format = kAmbientOcclusionFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    graph.addPass({
        .name = "no ambient occlusion",
        .color = {none, rhi::LoadOp::Clear},
        .clearColor = kNoOcclusion,
    });

    return none;
}

} // namespace yqlora
