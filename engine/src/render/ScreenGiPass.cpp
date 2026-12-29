#include "yqlora/render/ScreenGiPass.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <array>

namespace yqlora {

namespace {

constexpr std::string_view kScreenGiHistory = "screen gi";
constexpr std::string_view kColorHistory = "screen gi color";
constexpr std::string_view kDistanceHistory = "screen gi distance";
constexpr rhi::BindingSlot kFirstSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondSlot{kMaterialSet, 1};
constexpr rhi::BindingSlot kThirdSlot{kMaterialSet, 2};
constexpr rhi::BindingSlot kPreviousDistanceSlot{kMaterialSet, 3};
// Доля прошлых кадров: четыре луча на пиксель сходятся за десяток кадров.
constexpr float kHistoryWeight = 0.9f;

// Повторяет блок ScreenGi в engine/shaders/post/ssgi.glsl.
struct alignas(16) ScreenGiUniforms {
    Mat4 inverseViewProjection{1.0f};
    Mat4 viewProjection{1.0f};
    Mat4 previousViewProjection{1.0f};
    Vec3 cameraPosition{0.0f};
    float radius = 1.0f;
    Vec3 previousCameraPosition{0.0f};
    float intensity = 1.0f;
    Vec2 depthSize{1.0f};
    float historyWeight = 0.0f;
    int scale = 1;
    int frame = 0;
};

const UniformLayout kScreenGiBlock{
    "ScreenGi",
    {kMaterialSet, 4},
    sizeof(ScreenGiUniforms),
    {
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, inverseViewProjection),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, viewProjection),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, previousViewProjection),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, cameraPosition),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, radius),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, previousCameraPosition),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, intensity),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, depthSize),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, historyWeight),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, scale),
        YQLORA_UNIFORM_MEMBER(ScreenGiUniforms, frame),
    },
};

const UniformLayout* const kScreenGiLayouts[] = {&kScreenGiBlock};

std::unique_ptr<rhi::Texture> makeZero(rhi::Device& device, rhi::Format format, std::span<const std::byte> bytes)
{
    return device.createTexture({.format = format, .usage = rhi::kSampled}, bytes);
}

} // namespace

ScreenGiPass::ScreenGiPass(const RenderContext& context, HistoryTextures& history)
    : m_context(context)
    , m_history(history)
    , m_trace(context, programs::kSsgiTrace, kScreenGiFormat, kScreenGiLayouts)
    , m_denoise(context, programs::kSsgiDenoise, kScreenGiFormat, kScreenGiLayouts)
    , m_distance(context, programs::kSurfaceDistance, kDistanceFormat, kScreenGiLayouts)
    , m_copy(context, programs::kCopy, kHdrColorFormat)
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
    constexpr std::array<std::uint16_t, 4> kNoLight{};
    constexpr std::array<float, 1> kNoSurface{0.0f};
    m_noScreenGi = makeZero(context.device, kScreenGiFormat, std::as_bytes(std::span(kNoLight)));
    m_noDistance = makeZero(context.device, kDistanceFormat, std::as_bytes(std::span(kNoSurface)));
}

ScreenGiPass::~ScreenGiPass() = default;

bool ScreenGiPass::active(const std::optional<GiVolumeData>& gi)
{
    return gi && gi->intensity > 0.0f && gi->screenIntensity > 0.0f && gi->screenRadius > 0.0f;
}

ScreenGiPass::Textures ScreenGiPass::addNone(RenderGraph& graph) const
{
    return {.screenGi = graph.import(*m_noScreenGi), .surfaceDistance = graph.import(*m_noDistance)};
}

ScreenGiPass::Textures ScreenGiPass::addTo(RenderGraph& graph, const ViewInputs& inputs) const
{
    const rhi::TextureDesc depthDesc = graph.desc(inputs.depth);
    const rhi::TextureDesc full{
        .width = depthDesc.width,
        .height = depthDesc.height,
        .format = kScreenGiFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
    const HistoryTextures::Acquired light = m_history.acquire(
        {inputs.target, inputs.view.cameraNode, kScreenGiHistory},
        full
    );
    const HistoryTextures::Acquired color = m_history.acquire(
        {inputs.target, inputs.view.cameraNode, kColorHistory},
        {.width = depthDesc.width, .height = depthDesc.height, .format = kHdrColorFormat, .usage = full.usage}
    );
    const HistoryTextures::Acquired distanceHistory = m_history.acquire(
        {inputs.target, inputs.view.cameraNode, kDistanceHistory},
        {.width = depthDesc.width, .height = depthDesc.height, .format = kDistanceFormat, .usage = full.usage}
    );
    const RenderGraph::TextureId depth = inputs.depth;
    const RenderGraph::TextureId distance = graph.import(distanceHistory.current);
    // Расстояние каждый кадр: следующий сверяет с ним, что видел прошлый.
    const auto addDistance = [&](const UniformSlice& uniforms) {
        graph.addPass({
            .name = "surface distance",
            .color = {distance, rhi::LoadOp::Load},
            .reads = {depth},
            .record = [this, depth, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
                commands.bindPipeline(*m_distance.pipeline);
                commands.setTexture(kFirstSlot.set, kFirstSlot.binding, passes.texture(depth), *m_nearest);
                setUniforms(commands, kScreenGiBlock, uniforms);
                commands.draw(kFullscreenTriangleVertices);
            },
        });
    };
    const CameraData& camera = inputs.view.camera;
    const Mat4 jittered = glm::translate(Mat4(1.0f), Vec3(inputs.motion.jitter, 0.0f)) * camera.projection
                          * camera.view;
    const Vec2 depthSize(static_cast<float>(depthDesc.width), static_cast<float>(depthDesc.height));
    // Первый кадр вида: света и расстояний прошлого кадра ещё нет -
    // экранного GI тоже, а свет и расстояния этого кадра копируются для
    // следующего.
    if (color.fresh || distanceHistory.fresh) {
        addDistance(m_context.uniforms.push(
            ScreenGiUniforms{
                .inverseViewProjection = glm::inverse(jittered),
                .cameraPosition = camera.position,
                .depthSize = depthSize,
            }
        ));
        Textures none = addNone(graph);
        none.colorHistory = graph.import(color.current);

        return none;
    }
    const bool known = !light.fresh && !inputs.motion.fresh;
    const UniformSlice uniforms = m_context.uniforms.push(
        ScreenGiUniforms{
            .inverseViewProjection = glm::inverse(jittered),
            .viewProjection = jittered,
            .previousViewProjection = known ? inputs.motion.previousViewProjection : jittered,
            .cameraPosition = camera.position,
            .radius = inputs.radius,
            .previousCameraPosition = known ? inputs.motion.previousCameraPosition : camera.position,
            .intensity = inputs.intensity,
            .depthSize = depthSize,
            .historyWeight = known ? kHistoryWeight : 0.0f,
            .scale = kScale,
            .frame = static_cast<int>(inputs.motion.frame),
        }
    );

    const RenderGraph::TextureId previousColor = graph.import(color.previous);
    const RenderGraph::TextureId previousDistance = graph.import(distanceHistory.previous);
    const RenderGraph::TextureId traced = graph.create({
        .width = std::max(1, depthDesc.width / kScale),
        .height = std::max(1, depthDesc.height / kScale),
        .format = kScreenGiFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const RenderGraph::TextureId exposure = inputs.exposure;
    graph.addPass({
        .name = "ssgi trace",
        .color = {traced, rhi::LoadOp::Load},
        .reads = {depth, previousColor, exposure, previousDistance},
        .record = [this, depth, previousColor, exposure, previousDistance, uniforms](
                      rhi::CommandList& commands,
                      const RenderGraph& passes
                  ) {
            commands.bindPipeline(*m_trace.pipeline);
            commands.setTexture(kFirstSlot.set, kFirstSlot.binding, passes.texture(depth), *m_nearest);
            commands.setTexture(kSecondSlot.set, kSecondSlot.binding, passes.texture(previousColor), *m_linear);
            commands.setTexture(kThirdSlot.set, kThirdSlot.binding, passes.texture(exposure), *m_nearest);
            commands.setTexture(
                kPreviousDistanceSlot.set,
                kPreviousDistanceSlot.binding,
                passes.texture(previousDistance),
                *m_nearest
            );
            setUniforms(commands, kScreenGiBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    const RenderGraph::TextureId previous = graph.import(light.previous);
    const RenderGraph::TextureId denoised = graph.import(light.current);
    graph.addPass({
        .name = "ssgi denoise",
        .color = {denoised, rhi::LoadOp::Load},
        .reads = {depth, traced, previous, previousDistance},
        .record = [this, depth, traced, previous, previousDistance, uniforms](
                      rhi::CommandList& commands,
                      const RenderGraph& passes
                  ) {
            commands.bindPipeline(*m_denoise.pipeline);
            commands.setTexture(kFirstSlot.set, kFirstSlot.binding, passes.texture(depth), *m_nearest);
            commands.setTexture(kSecondSlot.set, kSecondSlot.binding, passes.texture(traced), *m_nearest);
            commands.setTexture(kThirdSlot.set, kThirdSlot.binding, passes.texture(previous), *m_linear);
            commands.setTexture(
                kPreviousDistanceSlot.set,
                kPreviousDistanceSlot.binding,
                passes.texture(previousDistance),
                *m_nearest
            );
            setUniforms(commands, kScreenGiBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    addDistance(uniforms);

    return {.screenGi = denoised, .surfaceDistance = distance, .colorHistory = graph.import(color.current)};
}

void ScreenGiPass::addColorCopy(RenderGraph& graph, RenderGraph::TextureId color, RenderGraph::TextureId history) const
{
    graph.addPass({
        .name = "ssgi color",
        .color = {history, rhi::LoadOp::Load},
        .reads = {color},
        .record = [this, color](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_copy.pipeline);
            commands.setTexture(kFirstSlot.set, kFirstSlot.binding, passes.texture(color), *m_nearest);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
}

} // namespace yqlora
