#include "yqlora/render/TaaPass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/HistoryTextures.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr std::uint32_t kFullscreenTriangleVertices = 3;
constexpr std::string_view kHistoryName = "taa";
constexpr rhi::BindingSlot kCurrentSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kHistorySlot{kMaterialSet, 1};
constexpr rhi::BindingSlot kVelocitySlot{kMaterialSet, 2};
constexpr rhi::BindingSlot kDepthSlot{kMaterialSet, 3};
constexpr rhi::BindingSlot kExposureSlot{kMaterialSet, 4};
constexpr rhi::BindingSlot kSourceSlot{kMaterialSet, 0};

// Повторяет блок Taa в engine/shaders/post/taa.frag.
struct alignas(16) TaaUniforms {
    Mat4 reprojection{1.0f};
    float sharpness = 0.0f;
    int fresh = 1;
};

const UniformLayout kTaaBlock{
    "Taa",
    {kMaterialSet, 5},
    sizeof(TaaUniforms),
    {
        YQLORA_UNIFORM_MEMBER(TaaUniforms, reprojection),
        YQLORA_UNIFORM_MEMBER(TaaUniforms, sharpness),
        YQLORA_UNIFORM_MEMBER(TaaUniforms, fresh),
    },
};

const UniformLayout* const kTaaLayouts[] = {&kTaaBlock};

rhi::PipelineDesc fullscreenPipeline(const rhi::Shader& shader, rhi::Format color)
{
    return {
        .shader = &shader,
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .colorFormat = color,
        .depthFormat = rhi::Format::None,
    };
}

} // namespace

TaaPass::TaaPass(const RenderContext& context, HistoryTextures& history)
    : m_context(context)
    , m_history(history)
    , m_shader(context.device.createShader(engineProgram(programs::kTaa, kTaaLayouts)))
    , m_pipeline(context.device.createPipeline(fullscreenPipeline(*m_shader, kHdrColorFormat)))
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

TaaPass::~TaaPass() = default;

RenderGraph::TextureId TaaPass::addTo(
    RenderGraph& graph,
    const Inputs& inputs,
    const ViewData& view,
    const ViewMotion& motion,
    const void* target,
    float sharpness
) const
{
    const rhi::TextureDesc& frame = graph.desc(inputs.hdr);
    const HistoryTextures::Acquired history = m_history.acquire(
        {target, view.cameraNode, kHistoryName},
        {
            .width = frame.width,
            .height = frame.height,
            .format = kHdrColorFormat,
            .usage = rhi::kColorTarget | rhi::kSampled,
        }
    );
    const RenderGraph::TextureId previous = graph.import(history.previous);
    const RenderGraph::TextureId result = graph.import(history.current);
    const Mat4 viewProjection = view.camera.projection * view.camera.view;
    const UniformSlice uniforms = m_context.uniforms.push(
        TaaUniforms{
            .reprojection = motion.previousViewProjection * glm::inverse(viewProjection),
            .sharpness = std::clamp(sharpness, 0.0f, 1.0f),
            .fresh = history.fresh || motion.fresh ? 1 : 0,
        }
    );
    graph.addPass({
        .name = "taa",
        .color = {result, rhi::LoadOp::Load},
        .reads = {inputs.hdr, previous, inputs.velocity, inputs.depth, inputs.exposure},
        .record = [this, inputs, previous, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_pipeline);
            const auto bind = [&](rhi::BindingSlot slot, RenderGraph::TextureId id, const rhi::Sampler& sampler) {
                commands.setTexture(slot.set, slot.binding, passes.texture(id), sampler);
            };
            bind(kCurrentSlot, inputs.hdr, *m_nearest);
            bind(kHistorySlot, previous, *m_linear);
            bind(kVelocitySlot, inputs.velocity, *m_nearest);
            bind(kDepthSlot, inputs.depth, *m_nearest);
            bind(kExposureSlot, inputs.exposure, *m_nearest);
            setUniforms(commands, kTaaBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return result;
}

FxaaPass::FxaaPass(const RenderContext& context)
    : m_shader(context.device.createShader(engineProgram(programs::kFxaa)))
    , m_pipeline(context.device.createPipeline(fullscreenPipeline(*m_shader, kOutputColorFormat)))
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

FxaaPass::~FxaaPass() = default;

void FxaaPass::addTo(RenderGraph& graph, RenderGraph::TextureId source, RenderGraph::TextureId target) const
{
    graph.addPass({
        .name = "fxaa",
        .color = {target, rhi::LoadOp::Load},
        .reads = {source},
        .record = [this, source](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_pipeline);
            commands.setTexture(kSourceSlot.set, kSourceSlot.binding, passes.texture(source), *m_sampler);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
}

} // namespace yqlora
