#include "yqlora/render/LensPass.hpp"

#include "yqlora/render/DownsamplePass.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kFirstTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondTexture{kMaterialSet, 1};
// Шахты видны, пока солнце не дальше этой доли кадра за его краем.
constexpr float kShaftsFadeOutside = 0.5f;

// Повторяет блок Flare в engine/shaders/post/flare.frag.
struct alignas(16) FlareUniforms {
    float threshold = 0.0f;
    float spacing = 0.0f;
    float haloWidth = 0.0f;
    float chromaticShift = 0.0f;
    float intensity = 0.0f;
    float aspect = 1.0f;
    int ghosts = 0;
    float haloIntensity = 0.0f;
};

const UniformLayout kFlareBlock{
    "Flare",
    {kMaterialSet, 1},
    sizeof(FlareUniforms),
    {
        YQLORA_UNIFORM_MEMBER(FlareUniforms, threshold),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, spacing),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, haloWidth),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, chromaticShift),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, intensity),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, aspect),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, ghosts),
        YQLORA_UNIFORM_MEMBER(FlareUniforms, haloIntensity),
    },
};

// Повторяет блок Shafts в engine/shaders/post/shafts.frag.
struct alignas(16) ShaftsUniforms {
    Vec3 tint{1.0f};
    float intensity = 0.0f;
    Vec2 sun{0.5f};
    float reach = 0.0f;
    float decay = 0.0f;
    float visibility = 0.0f;
    int samples = 1;
};

const UniformLayout kShaftsBlock{
    "Shafts",
    {kMaterialSet, 2},
    sizeof(ShaftsUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, tint),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, intensity),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, sun),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, reach),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, decay),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, visibility),
        YQLORA_UNIFORM_MEMBER(ShaftsUniforms, samples),
    },
};

const UniformLayout* const kFlareLayouts[] = {&kFlareBlock};
const UniformLayout* const kShaftsLayouts[] = {&kShaftsBlock};

rhi::TextureDesc halfOf(const rhi::TextureDesc& frame)
{
    return {
        .width = std::max(1, frame.width / 2),
        .height = std::max(1, frame.height / 2),
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
}

} // namespace

std::optional<SunOnScreen> sunOnScreen(const FrameData& frame, const ViewData& view)
{
    const auto sun = std::ranges::find_if(frame.lights, [](const LightData& light) {
        return light.sun;
    });
    if (sun == frame.lights.end()) {
        return std::nullopt;
    }
    // Солнце бесконечно далеко: направление к нему, w = 0.
    const Vec4 clip = view.camera.projection * view.camera.view * Vec4(-sun->direction, 0.0f);
    if (clip.w <= 0.0f) {
        return std::nullopt;
    }
    const Vec2 uv = Vec2(clip) / clip.w * 0.5f + 0.5f;
    const Vec2 outside = glm::max(glm::abs(uv - 0.5f) - 0.5f, Vec2(0.0f));
    const float visibility = std::clamp(1.0f - glm::length(outside) / kShaftsFadeOutside, 0.0f, 1.0f);
    if (visibility <= 0.0f) {
        return std::nullopt;
    }

    return SunOnScreen{uv, visibility};
}

LensPass::LensPass(const RenderContext& context, const DownsamplePass& downsample)
    : m_context(context)
    , m_downsample(downsample)
    , m_flare(context, programs::kFlare, kHdrColorFormat, kFlareLayouts)
    , m_shafts(context, programs::kShafts, kHdrColorFormat, kShaftsLayouts)
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

LensPass::~LensPass() = default;

RenderGraph::TextureId LensPass::addFlare(
    RenderGraph& graph,
    RenderGraph::TextureId hdr,
    const LensFlare& settings
) const
{
    // Блики собираются по кадру вдвое меньше и ещё раз уменьшаются: их края
    // мягкие, как у отражений вне фокуса.
    const std::vector<RenderGraph::TextureId> half = m_downsample.addTo(graph, hdr, 1);
    const RenderGraph::TextureId source = half.empty() ? hdr : half.front();
    const rhi::TextureDesc& size = graph.desc(source);
    const RenderGraph::TextureId ghosts = graph.create({
        .width = size.width,
        .height = size.height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const UniformSlice uniforms = m_context.uniforms.push(
        FlareUniforms{
            .threshold = std::max(settings.threshold, 0.0f),
            .spacing = std::clamp(settings.spacing, 0.0f, 1.0f),
            .haloWidth = std::clamp(settings.haloWidth, 0.0f, 1.0f),
            .chromaticShift = std::max(settings.chromaticShift, 0.0f),
            .intensity = std::max(settings.intensity, 0.0f),
            .aspect = static_cast<float>(size.width) / static_cast<float>(std::max(size.height, 1)),
            .ghosts = std::clamp(settings.ghosts, 0, kMaxFlareGhosts),
            .haloIntensity = std::clamp(settings.haloIntensity, 0.0f, 1.0f),
        }
    );
    graph.addPass({
        .name = "lens flare",
        .color = {ghosts, rhi::LoadOp::Load},
        .reads = {source},
        .record = [this, source, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_flare.pipeline);
            commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(source), *m_linear);
            setUniforms(commands, kFlareBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    const std::vector<RenderGraph::TextureId> soft = m_downsample.addTo(graph, ghosts, 1);

    return soft.empty() ? ghosts : soft.front();
}

std::optional<RenderGraph::TextureId> LensPass::addShafts(
    RenderGraph& graph,
    RenderGraph::TextureId hdr,
    RenderGraph::TextureId depth,
    const FrameData& frame,
    const ViewData& view,
    const LightShafts& settings
) const
{
    const std::optional<SunOnScreen> sun = sunOnScreen(frame, view);
    if (!sun) {
        return std::nullopt;
    }
    const RenderGraph::TextureId shafts = graph.create(halfOf(graph.desc(hdr)));
    const UniformSlice uniforms = m_context.uniforms.push(
        ShaftsUniforms{
            .tint = math::srgbToLinear(settings.tint),
            .intensity = std::max(settings.intensity, 0.0f),
            .sun = sun->uv,
            .reach = std::clamp(settings.length, 0.0f, 1.0f),
            .decay = std::clamp(settings.decay, 0.0f, 1.0f),
            .visibility = sun->visibility,
            .samples = std::clamp(settings.samples, 1, kMaxShaftSamples),
        }
    );
    graph.addPass({
        .name = "light shafts",
        .color = {shafts, rhi::LoadOp::Load},
        .reads = {hdr, depth},
        .record = [this, hdr, depth, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_shafts.pipeline);
            commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(hdr), *m_linear);
            commands.setTexture(kSecondTexture.set, kSecondTexture.binding, passes.texture(depth), *m_linear);
            setUniforms(commands, kShaftsBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return shafts;
}

} // namespace yqlora
