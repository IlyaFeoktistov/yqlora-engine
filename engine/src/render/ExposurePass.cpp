#include "yqlora/render/ExposurePass.hpp"

#include "yqlora/render/DownsamplePass.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

constexpr std::uint32_t kFullscreenTriangleVertices = 3;
constexpr rhi::BindingSlot kFirstTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondTexture{kMaterialSet, 1};
constexpr std::string_view kHistoryName = "exposure";

// Повторяет блок Metering в engine/shaders/post/luminance.frag.
struct alignas(16) MeteringUniforms {
    int mode = 0;
    float aspect = 1.0f;
};

const UniformLayout kMeteringBlock{
    "Metering",
    {kMaterialSet, 2},
    sizeof(MeteringUniforms),
    {
        YQLORA_UNIFORM_MEMBER(MeteringUniforms, mode),
        YQLORA_UNIFORM_MEMBER(MeteringUniforms, aspect),
    },
};

// Повторяет блок Adaptation в engine/shaders/post/adapt.frag.
struct alignas(16) AdaptationUniforms {
    float minEv = 0.0f;
    float maxEv = 0.0f;
    float compensation = 0.0f;
    float speedUp = 0.0f;
    float speedDown = 0.0f;
    float deltaTime = 0.0f;
    int fresh = 0;
};

const UniformLayout kAdaptationBlock{
    "Adaptation",
    {kMaterialSet, 2},
    sizeof(AdaptationUniforms),
    {
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, minEv),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, maxEv),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, compensation),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, speedUp),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, speedDown),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, deltaTime),
        YQLORA_UNIFORM_MEMBER(AdaptationUniforms, fresh),
    },
};

const UniformLayout* const kMeteringLayouts[] = {&kMeteringBlock};
const UniformLayout* const kAdaptationLayouts[] = {&kAdaptationBlock};

const rhi::TextureDesc kExposureDesc{
    .format = ExposurePass::kExposureFormat,
    .usage = rhi::kColorTarget | rhi::kSampled,
};

// Пределы автоэкспозиции так, чтобы min не был больше max.
struct EvRange {
    float min = 0.0f;
    float max = 0.0f;
};

EvRange evRange(const AutoExposure& settings)
{
    return {std::min(settings.minEv, settings.maxEv), std::max(settings.minEv, settings.maxEv)};
}

} // namespace

ExposurePass::ExposurePass(const RenderContext& context, HistoryTextures& history, const DownsamplePass& downsample)
    : m_context(context)
    , m_history(history)
    , m_downsample(downsample)
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    // Замер вдвое меньше кадра: линейное чтение усредняет четыре пикселя.
    , m_linearSampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
    const auto program = [&](std::string_view name, std::span<const UniformLayout* const> layouts, rhi::Format format) {
        Program result;
        result.shader = context.device.createShader(engineProgram(name, layouts));
        result.pipeline = context.device.createPipeline({
            .shader = result.shader.get(),
            .depthTest = false,
            .depthWrite = false,
            .cull = rhi::CullMode::None,
            .colorFormat = format,
            .depthFormat = rhi::Format::None,
        });

        return result;
    };
    m_luminance = program(programs::kLuminance, kMeteringLayouts, kHdrColorFormat);
    m_adapt = program(programs::kAdapt, kAdaptationLayouts, kExposureFormat);
}

ExposurePass::~ExposurePass() = default;

ExposurePass::ViewExposureIds ExposurePass::addTo(RenderGraph& graph, const ViewData& view, const void* target) const
{
    const AutoExposure& settings = view.postProcess.autoExposure;
    if (!settings.enabled) {
        const RenderGraph::TextureId exposure = graph.create(kExposureDesc);
        graph.addPass({
            .name = "exposure",
            .color = {exposure, rhi::LoadOp::Clear},
            .clearColor = Vec4(view.exposure.factor, 0.0f, 0.0f, 1.0f),
        });

        return {.drawn = exposure};
    }

    const HistoryTextures::Acquired history = m_history.acquire({target, view.cameraNode, kHistoryName}, kExposureDesc);
    const ViewExposureIds ids{
        .drawn = graph.import(history.previous),
        .next = graph.import(history.current),
        .fresh = history.fresh,
    };
    if (history.fresh) {
        // Прошлого кадра нет: первый рисуется с ручной экспозицией камеры в
        // пределах автоэкспозиции, а следующая ставится сразу.
        const EvRange range = evRange(settings);
        const float ev = std::clamp(exposureEv(view.exposure.factor), range.min, range.max) - settings.compensation;
        graph.addPass({
            .name = "exposure start",
            .color = {ids.drawn, rhi::LoadOp::Clear},
            .clearColor = Vec4(exposureFactor(ev), 0.0f, 0.0f, 1.0f),
        });
    }

    return ids;
}

void ExposurePass::addAdaptation(
    RenderGraph& graph,
    const ViewData& view,
    const ViewExposureIds& ids,
    RenderGraph::TextureId hdr,
    float deltaTime
) const
{
    if (!ids.next) {
        return;
    }
    const AutoExposure& settings = view.postProcess.autoExposure;
    const rhi::TextureDesc& frame = graph.desc(hdr);
    const RenderGraph::TextureId luminance = graph.create({
        .width = std::max(1, frame.width / 2),
        .height = std::max(1, frame.height / 2),
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const UniformSlice metering = m_context.uniforms.push(
        MeteringUniforms{
            .mode = static_cast<int>(settings.metering),
            .aspect = static_cast<float>(frame.width) / static_cast<float>(std::max(frame.height, 1)),
        }
    );
    const RenderGraph::TextureId drawn = ids.drawn;
    graph.addPass({
        .name = "exposure luminance",
        .color = {luminance, rhi::LoadOp::Load},
        .reads = {hdr, drawn},
        .record = [this, hdr, drawn, metering](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_luminance.pipeline);
            commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(hdr), *m_linearSampler);
            commands.setTexture(kSecondTexture.set, kSecondTexture.binding, passes.texture(drawn), *m_sampler);
            setUniforms(commands, kMeteringBlock, metering);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    const std::vector<RenderGraph::TextureId> chain = m_downsample.addTo(graph, luminance);
    const RenderGraph::TextureId average = chain.empty() ? luminance : chain.back();

    const EvRange range = evRange(settings);
    const UniformSlice adaptation = m_context.uniforms.push(
        AdaptationUniforms{
            .minEv = range.min,
            .maxEv = range.max,
            .compensation = settings.compensation,
            .speedUp = std::max(settings.speedUp, 0.0f),
            .speedDown = std::max(settings.speedDown, 0.0f),
            .deltaTime = std::max(deltaTime, 0.0f),
            .fresh = ids.fresh ? 1 : 0,
        }
    );
    graph.addPass({
        .name = "exposure adaptation",
        .color = {*ids.next, rhi::LoadOp::Load},
        .reads = {average, drawn},
        .record = [this, average, drawn, adaptation](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_adapt.pipeline);
            commands.setTexture(kFirstTexture.set, kFirstTexture.binding, passes.texture(average), *m_sampler);
            commands.setTexture(kSecondTexture.set, kSecondTexture.binding, passes.texture(drawn), *m_sampler);
            setUniforms(commands, kAdaptationBlock, adaptation);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
}

} // namespace yqlora
