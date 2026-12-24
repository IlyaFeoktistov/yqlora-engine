#include "yqlora/render/UpscalePass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/MaterialBlock.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr std::uint32_t kFullscreenTriangleVertices = 3;
constexpr rhi::BindingSlot kSourceSlot{kMaterialSet, 0};
constexpr rhi::BindingSlot kUpscaleBlockSlot{kMaterialSet, 1};

// Повторяет блок Upscale в engine/shaders/upscale/upscale.glsl.
struct alignas(16) UpscaleUniforms {
    Vec2 inputSize{0.0f};
    Vec2 outputSize{0.0f};
    float sharpnessStops = 0.0f;
};

const UniformLayout kUpscaleBlock{
    "Upscale",
    kUpscaleBlockSlot,
    sizeof(UpscaleUniforms),
    {
        YQLORA_UNIFORM_MEMBER(UpscaleUniforms, inputSize),
        YQLORA_UNIFORM_MEMBER(UpscaleUniforms, outputSize),
        YQLORA_UNIFORM_MEMBER(UpscaleUniforms, sharpnessStops),
    },
};

const UniformLayout* const kUpscaleLayouts[] = {&kUpscaleBlock};

Vec2 sizeOf(const rhi::TextureDesc& desc)
{
    return {static_cast<float>(desc.width), static_cast<float>(desc.height)};
}

} // namespace

UpscalePass::UpscalePass(const RenderContext& context)
    : m_context(context)
    , m_easu(makeStage(programs::kEasu))
    , m_rcas(makeStage(programs::kRcas))
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

UpscalePass::~UpscalePass() = default;

UpscalePass::Stage UpscalePass::makeStage(std::string_view program) const
{
    Stage stage;
    stage.shader = m_context.device.createShader(engineProgram(program, kUpscaleLayouts));
    stage.pipeline = m_context.device.createPipeline({
        .shader = stage.shader.get(),
        .depthTest = false,
        .depthWrite = false,
        .cull = rhi::CullMode::None,
        .colorFormat = kOutputColorFormat,
        .depthFormat = rhi::Format::None,
    });

    return stage;
}

void UpscalePass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId source,
    RenderGraph::TextureId target,
    float sharpness
) const
{
    const rhi::TextureDesc& output = graph.desc(target);
    const RenderGraph::TextureId upscaled = graph.create({
        .width = output.width,
        .height = output.height,
        .format = kOutputColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const UniformSlice uniforms = m_context.uniforms.push(
        UpscaleUniforms{
            .inputSize = sizeOf(graph.desc(source)),
            .outputSize = sizeOf(output),
            .sharpnessStops = (1.0f - std::clamp(sharpness, 0.0f, 1.0f)) * kSoftestSharpnessStops,
        }
    );
    const auto stagePass =
        [&](const char* name, const Stage& stage, RenderGraph::TextureId from, RenderGraph::TextureId to) {
            graph.addPass({
                .name = name,
                // Весь кадр перезаписывается, стирать незачем.
                .color = {to, rhi::LoadOp::Load},
                .reads = {from},
                .record = [this, &stage, from, uniforms](rhi::CommandList& commands, const RenderGraph& passes) {
                    commands.bindPipeline(*stage.pipeline);
                    commands.setTexture(kSourceSlot.set, kSourceSlot.binding, passes.texture(from), *m_sampler);
                    setUniforms(commands, kUpscaleBlock, uniforms);
                    commands.draw(kFullscreenTriangleVertices);
                },
            });
        };
    stagePass("upscale easu", m_easu, source, upscaled);
    stagePass("upscale rcas", m_rcas, upscaled, target);
}

} // namespace yqlora
