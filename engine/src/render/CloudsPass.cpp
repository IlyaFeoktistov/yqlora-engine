#include "yqlora/render/CloudsPass.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace yqlora {

namespace {

constexpr std::string_view kHistoryName = "clouds";
// Поле материала неба, которое включает облака.
constexpr std::string_view kCloudsField = "clouds";
constexpr std::string_view kCoverageField = "cloudCoverage";
constexpr rhi::BindingSlot kCurrentSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kHistorySlot{kMaterialSet, 1};
// Доля прошлых кадров: шум шагов марша сходится за десяток кадров.
constexpr float kHistoryWeight = 0.9f;
constexpr rhi::Format kNoiseFormat = rhi::Format::Rgba8;

// Повторяет блок CloudNoise в engine/shaders/post/cloud_noise.frag.
struct alignas(16) CloudNoiseUniforms {
    int slice = 0;
    int size = 1;
    int detail = 0;
};

const UniformLayout kCloudNoiseBlock{
    "CloudNoise",
    {kMaterialSet, 0},
    sizeof(CloudNoiseUniforms),
    {
        YQLORA_UNIFORM_MEMBER(CloudNoiseUniforms, slice),
        YQLORA_UNIFORM_MEMBER(CloudNoiseUniforms, size),
        YQLORA_UNIFORM_MEMBER(CloudNoiseUniforms, detail),
    },
};

// Повторяет блок CloudsResolve в engine/shaders/post/clouds_resolve.frag.
struct alignas(16) CloudsResolveUniforms {
    Mat4 reprojection{1.0f};
    float historyWeight = 0.0f;
};

const UniformLayout kCloudsResolveBlock{
    "CloudsResolve",
    {kMaterialSet, 2},
    sizeof(CloudsResolveUniforms),
    {
        YQLORA_UNIFORM_MEMBER(CloudsResolveUniforms, reprojection),
        YQLORA_UNIFORM_MEMBER(CloudsResolveUniforms, historyWeight),
    },
};

const UniformLayout* const kNoiseLayouts[] = {&kCloudNoiseBlock};
const UniformLayout* const kResolveLayouts[] = {&kCloudsResolveBlock};

std::unique_ptr<rhi::Texture> makeVolume(rhi::Device& device, int size)
{
    return device.createTexture({
        .width = size,
        .height = size,
        .format = kNoiseFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
        .volume = true,
        .depth = size,
    });
}

std::unique_ptr<rhi::Texture> makeNoClouds(rhi::Device& device)
{
    const std::array<std::uint16_t, 4>
        pixel{math::toHalf(0.0f), math::toHalf(0.0f), math::toHalf(0.0f), math::toHalf(1.0f)};

    return device.createTexture(
        {.format = CloudsPass::kCloudsFormat, .usage = rhi::kSampled},
        std::as_bytes(std::span(pixel))
    );
}

const FrameOverrides* skyOverrides(const FrameData& frame)
{
    return frame.environment.skyOverrides == DrawItem::kNoOverrides ? nullptr
                                                                    : &frame.overrides[frame.environment.skyOverrides];
}

// Из NDC этого кадра в NDC прошлого для направлений: сдвиг камеры облакам,
// которые в километрах, не важен - только поворот.
Mat4 directionReprojection(const CameraData& camera, const Mat4& previousViewProjection)
{
    const Mat4 rotation = camera.projection * Mat4(Mat3(camera.view));
    // Точка дальней плоскости как направление (w = 0): прошлая проекция
    // берёт только её поворот.
    Mat4 toDirection(1.0f);
    toDirection[3][3] = 0.0f;

    return previousViewProjection * toDirection * glm::inverse(rotation);
}

} // namespace

CloudsPass::CloudsPass(const RenderContext& context, HistoryTextures& history)
    : m_context(context)
    , m_history(history)
    , m_noise(context, programs::kCloudNoise, kNoiseFormat, kNoiseLayouts)
    , m_resolve(context, programs::kCloudsResolve, kCloudsFormat, kResolveLayouts)
    , m_repeat(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Repeat, .mipmaps = false})
      )
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_shape(makeVolume(context.device, kShapeSize))
    , m_detail(makeVolume(context.device, kDetailSize))
    , m_none(makeNoClouds(context.device))
{
}

CloudsPass::~CloudsPass() = default;

bool CloudsPass::active(const FrameData& frame)
{
    if (!frame.environment.sky) {
        return false;
    }
    const FrameMaterial& material = frame.materials[*frame.environment.sky];
    if (!material.shader || !material.shader->cloudsDesc) {
        return false;
    }
    const FrameOverrides* overrides = skyOverrides(frame);
    const std::optional<float> clouds = materialNumber(material, overrides, kCloudsField);
    const std::optional<float> coverage = materialNumber(material, overrides, kCoverageField);

    return clouds.value_or(1.0f) > 0.0f && coverage.value_or(1.0f) > 0.0f;
}

CloudsPass::Noise CloudsPass::addNoise(RenderGraph& graph)
{
    const Noise noise{graph.import(*m_shape), graph.import(*m_detail)};
    if (m_noiseDrawn) {
        return noise;
    }
    m_noiseDrawn = true;
    for (const auto& [texture, size, detail] : {
             std::tuple{noise.shape, kShapeSize, 0},
             std::tuple{noise.detail, kDetailSize, 1},
         }) {
        for (int slice = 0; slice < size; ++slice) {
            const UniformSlice uniforms = m_context.uniforms.push(
                CloudNoiseUniforms{.slice = slice, .size = size, .detail = detail}
            );
            graph.addPass({
                .name = "cloud noise " + std::to_string(slice),
                .color = {texture, rhi::LoadOp::Load, slice},
                .record = [this, uniforms](rhi::CommandList& commands, const RenderGraph&) {
                    commands.bindPipeline(*m_noise.pipeline);
                    setUniforms(commands, kCloudNoiseBlock, uniforms);
                    commands.draw(kFullscreenTriangleVertices);
                },
            });
        }
    }

    return noise;
}

RenderGraph::TextureId CloudsPass::addNone(RenderGraph& graph) const
{
    return graph.import(*m_none);
}

RenderGraph::TextureId CloudsPass::addTo(RenderGraph& graph, const ViewInputs& inputs) const
{
    const FrameMaterial& material = inputs.frame.materials[*inputs.frame.environment.sky];
    const FrameOverrides* overrides = skyOverrides(inputs.frame);
    const rhi::TextureDesc desc{
        .width = std::max(1, inputs.frameSize.x / kScale),
        .height = std::max(1, inputs.frameSize.y / kScale),
        .format = kCloudsFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
    const RenderGraph::TextureId current = graph.create(desc);
    graph.addPass({
        .name = "clouds",
        .color = {current, rhi::LoadOp::Load},
        .reads = inputs.textures.reads(),
        .record = [this, &material, overrides, resources = inputs.resources, textures = inputs.textures](
                      rhi::CommandList& commands,
                      const RenderGraph& passes
                  ) {
            const rhi::Pipeline*
                pipeline = m_context.pipelines.get(material, MaterialPass::SkyClouds, kCloudsFormat, rhi::Format::None);
            if (!pipeline) {
                return;
            }
            commands.bindPipeline(*pipeline);
            bindEngineResources(commands, *pipeline->desc().shader, withTextures(resources, passes, textures));
            bindMaterial(commands, m_context, *pipeline->desc().shader, material, overrides);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    const HistoryTextures::Acquired history = m_history.acquire(
        {inputs.target, inputs.view.cameraNode, kHistoryName},
        desc
    );
    const RenderGraph::TextureId previous = graph.import(history.previous);
    const RenderGraph::TextureId resolved = graph.import(history.current);
    const UniformSlice uniforms = m_context.uniforms.push(
        CloudsResolveUniforms{
            .reprojection = directionReprojection(inputs.view.camera, inputs.motion.previousViewProjection),
            .historyWeight = history.fresh || inputs.motion.fresh ? 0.0f : kHistoryWeight,
        }
    );
    graph.addPass({
        .name = "clouds resolve",
        .color = {resolved, rhi::LoadOp::Load},
        .reads = {current, previous},
        .record = [this, current, previous, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_resolve.pipeline);
            commands.setTexture(kCurrentSlot.set, kCurrentSlot.binding, passes.texture(current), *m_linear);
            commands.setTexture(kHistorySlot.set, kHistorySlot.binding, passes.texture(previous), *m_linear);
            setUniforms(commands, kCloudsResolveBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return resolved;
}

} // namespace yqlora
