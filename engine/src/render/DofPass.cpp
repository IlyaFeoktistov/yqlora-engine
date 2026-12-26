#include "yqlora/render/DofPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kFirstTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondTexture{kMaterialSet, 1};
constexpr rhi::BindingSlot kThirdTexture{kMaterialSet, 2};
constexpr float kMillimetresPerMetre = 1000.0f;
// Высота кадра, к которой отнесён DepthOfField::maxBlur.
constexpr float kReferenceHeight = 1080.0f;
// Выборок размытия примерно столько при наибольшем радиусе: их число на
// спирали растёт как квадрат радиуса, деленный на удвоенный шаг.
constexpr float kBlurSamples = 80.0f;
constexpr float kMinRadiusScale = 0.5f;

// Повторяет блок Dof в engine/shaders/post/dof.glsl.
struct alignas(16) DofUniforms {
    Mat4 inverseProjection{1.0f};
    float focusDistance = 0.0f;
    float cocScale = 0.0f;
    float maxRadius = 0.0f;
    int blades = 0;
    int nearBlur = 0;
    int farBlur = 0;
    float radiusScale = 1.0f;
};

const UniformLayout kDofBlock{
    "Dof",
    {kMaterialSet, 4},
    sizeof(DofUniforms),
    {
        YQLORA_UNIFORM_MEMBER(DofUniforms, inverseProjection),
        YQLORA_UNIFORM_MEMBER(DofUniforms, focusDistance),
        YQLORA_UNIFORM_MEMBER(DofUniforms, cocScale),
        YQLORA_UNIFORM_MEMBER(DofUniforms, maxRadius),
        YQLORA_UNIFORM_MEMBER(DofUniforms, blades),
        YQLORA_UNIFORM_MEMBER(DofUniforms, nearBlur),
        YQLORA_UNIFORM_MEMBER(DofUniforms, farBlur),
        YQLORA_UNIFORM_MEMBER(DofUniforms, radiusScale),
    },
};

const UniformLayout* const kDofLayouts[] = {&kDofBlock};

} // namespace

float circleOfConfusionScale(const DepthOfField& settings, float tanHalfFov, float height)
{
    const float sensor = std::max(settings.sensorHeight, 1e-3f);
    const float focal = 0.5f * sensor / std::max(tanHalfFov, 1e-4f);
    const float focus = std::max(settings.focusDistance * kMillimetresPerMetre, focal * 1.01f);
    const float aperture = std::clamp(settings.aperture, kMinAperture, kMaxAperture);
    const float diameter = focal * focal / (aperture * (focus - focal));

    return 0.5f * diameter / sensor * height;
}

DofPass::DofPass(const RenderContext& context)
    : m_context(context)
    , m_coc(context, programs::kDofCoc, kHdrColorFormat, kDofLayouts)
    , m_blur(context, programs::kDofBlur, kHdrColorFormat, kDofLayouts)
    , m_composite(context, programs::kDofComposite, kHdrColorFormat, kDofLayouts)
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

DofPass::~DofPass() = default;

RenderGraph::TextureId DofPass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId hdr,
    RenderGraph::TextureId depth,
    const ViewData& view,
    const DepthOfField& settings
) const
{
    const rhi::TextureDesc& frame = graph.desc(hdr);
    const float height = static_cast<float>(frame.height);
    const float tanHalfFov = 1.0f / view.camera.projection[1][1];
    const float maxRadius = settings.maxBlur * height / kReferenceHeight;
    const DofUniforms full{
        .inverseProjection = glm::inverse(view.camera.projection),
        .focusDistance = settings.focusDistance,
        .cocScale = circleOfConfusionScale(settings, tanHalfFov, height),
        .maxRadius = maxRadius,
        .blades = settings.blades,
        .nearBlur = settings.nearBlur ? 1 : 0,
        .farBlur = settings.farBlur ? 1 : 0,
    };
    // Размытие - в половинном размере: кружки и предел вдвое меньше.
    DofUniforms half = full;
    half.cocScale *= 0.5f;
    half.maxRadius *= 0.5f;
    half.radiusScale = std::max(kMinRadiusScale, half.maxRadius * half.maxRadius / (2.0f * kBlurSamples));
    const UniformSlice fullSlice = m_context.uniforms.push(full);
    const UniformSlice halfSlice = m_context.uniforms.push(half);

    const rhi::TextureDesc halfDesc{
        .width = std::max(1, frame.width / 2),
        .height = std::max(1, frame.height / 2),
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
    const RenderGraph::TextureId coc = graph.create(halfDesc);
    const RenderGraph::TextureId blurred = graph.create(halfDesc);
    const RenderGraph::TextureId result = graph.create({
        .width = frame.width,
        .height = frame.height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const auto bind = [](rhi::CommandList& commands,
                         const RenderGraph& passes,
                         rhi::BindingSlot slot,
                         RenderGraph::TextureId id,
                         const rhi::Sampler& sampler) {
        commands.setTexture(slot.set, slot.binding, passes.texture(id), sampler);
    };
    graph.addPass({
        .name = "dof coc",
        .color = {coc, rhi::LoadOp::Load},
        .reads = {hdr, depth},
        .record = [this, hdr, depth, halfSlice, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_coc.pipeline);
            bind(commands, passes, kFirstTexture, hdr, *m_linear);
            bind(commands, passes, kSecondTexture, depth, *m_nearest);
            setUniforms(commands, kDofBlock, halfSlice);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    graph.addPass({
        .name = "dof blur",
        .color = {blurred, rhi::LoadOp::Load},
        .reads = {coc},
        .record = [this, coc, halfSlice, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_blur.pipeline);
            bind(commands, passes, kFirstTexture, coc, *m_linear);
            setUniforms(commands, kDofBlock, halfSlice);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    graph.addPass({
        .name = "dof composite",
        .color = {result, rhi::LoadOp::Load},
        .reads = {hdr, depth, blurred},
        .record = [this, hdr, depth, blurred, fullSlice, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_composite.pipeline);
            bind(commands, passes, kFirstTexture, hdr, *m_nearest);
            bind(commands, passes, kSecondTexture, depth, *m_nearest);
            bind(commands, passes, kThirdTexture, blurred, *m_linear);
            setUniforms(commands, kDofBlock, fullSlice);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return result;
}

} // namespace yqlora
