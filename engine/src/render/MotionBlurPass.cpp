#include "yqlora/render/MotionBlurPass.hpp"

#include "yqlora/render/DepthPrepass.hpp"
#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr rhi::BindingSlot kFirstTexture{kMaterialSet, 0};
constexpr rhi::BindingSlot kSecondTexture{kMaterialSet, 1};
constexpr rhi::BindingSlot kThirdTexture{kMaterialSet, 2};
constexpr rhi::BindingSlot kFourthTexture{kMaterialSet, 3};

// Повторяет блок MotionBlur в engine/shaders/post/motion_blur.glsl.
struct alignas(16) MotionBlurUniforms {
    Mat4 reprojection{1.0f};
    Mat4 inverseProjection{1.0f};
    float shutter = 0.0f;
    float cameraShare = 0.0f;
    float objectShare = 0.0f;
    float maxLength = 0.0f;
    int samples = 0;
    int tileSize = 1;
};

const UniformLayout kMotionBlurBlock{
    "MotionBlur",
    {kMaterialSet, 4},
    sizeof(MotionBlurUniforms),
    {
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, reprojection),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, inverseProjection),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, shutter),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, cameraShare),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, objectShare),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, maxLength),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, samples),
        YQLORA_UNIFORM_MEMBER(MotionBlurUniforms, tileSize),
    },
};

const UniformLayout* const kMotionBlurLayouts[] = {&kMotionBlurBlock};

} // namespace

MotionBlurPass::MotionBlurPass(const RenderContext& context)
    : m_context(context)
    , m_tiles(context, programs::kMotionTile, DepthPrepass::kVelocityFormat, kMotionBlurLayouts)
    , m_neighbors(context, programs::kMotionNeighbors, DepthPrepass::kVelocityFormat)
    , m_blur(context, programs::kMotionBlur, kHdrColorFormat, kMotionBlurLayouts)
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

MotionBlurPass::~MotionBlurPass() = default;

RenderGraph::TextureId MotionBlurPass::addTo(
    RenderGraph& graph,
    const Inputs& inputs,
    const ViewData& view,
    const ViewMotion& motion,
    const MotionBlur& settings
) const
{
    const rhi::TextureDesc& frame = graph.desc(inputs.color);
    const Mat4 viewProjection = view.camera.projection * view.camera.view;
    const UniformSlice uniforms = m_context.uniforms.push(
        MotionBlurUniforms{
            .reprojection = motion.previousViewProjection * glm::inverse(viewProjection),
            .inverseProjection = glm::inverse(view.camera.projection),
            .shutter = std::clamp(settings.shutterAngle, 0.0f, kMaxShutterAngle) / kMaxShutterAngle,
            .cameraShare = std::clamp(settings.cameraShare, 0.0f, 1.0f),
            .objectShare = std::clamp(settings.objectShare, 0.0f, 1.0f),
            .maxLength = std::max(settings.maxBlur, 0.0f) * static_cast<float>(frame.height),
            .samples = std::clamp(settings.samples, 2, kMaxMotionBlurSamples),
            .tileSize = kTileSize,
        }
    );
    const rhi::TextureDesc tileDesc{
        .width = (frame.width + kTileSize - 1) / kTileSize,
        .height = (frame.height + kTileSize - 1) / kTileSize,
        .format = DepthPrepass::kVelocityFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    };
    const RenderGraph::TextureId tiles = graph.create(tileDesc);
    const RenderGraph::TextureId neighbors = graph.create(tileDesc);
    const RenderGraph::TextureId result = graph.create({
        .width = frame.width,
        .height = frame.height,
        .format = kHdrColorFormat,
        .usage = rhi::kColorTarget | rhi::kSampled,
    });
    const auto bind = [this](
                          rhi::CommandList& commands,
                          const RenderGraph& passes,
                          rhi::BindingSlot slot,
                          RenderGraph::TextureId id
                      ) {
        commands.setTexture(slot.set, slot.binding, passes.texture(id), *m_nearest);
    };
    graph.addPass({
        .name = "motion blur tiles",
        .color = {tiles, rhi::LoadOp::Load},
        .reads = {inputs.velocity, inputs.depth},
        .record = [this, inputs, uniforms, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_tiles.pipeline);
            bind(commands, passes, kFirstTexture, inputs.velocity);
            bind(commands, passes, kSecondTexture, inputs.depth);
            setUniforms(commands, kMotionBlurBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    graph.addPass({
        .name = "motion blur neighbors",
        .color = {neighbors, rhi::LoadOp::Load},
        .reads = {tiles},
        .record = [this, tiles, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_neighbors.pipeline);
            bind(commands, passes, kFirstTexture, tiles);
            commands.draw(kFullscreenTriangleVertices);
        },
    });
    graph.addPass({
        .name = "motion blur",
        .color = {result, rhi::LoadOp::Load},
        .reads = {inputs.color, inputs.velocity, inputs.depth, neighbors},
        .record = [this, inputs, neighbors, uniforms, bind](rhi::CommandList& commands, const RenderGraph& passes) {
            commands.bindPipeline(*m_blur.pipeline);
            bind(commands, passes, kFirstTexture, inputs.color);
            bind(commands, passes, kSecondTexture, inputs.velocity);
            bind(commands, passes, kThirdTexture, inputs.depth);
            bind(commands, passes, kFourthTexture, neighbors);
            setUniforms(commands, kMotionBlurBlock, uniforms);
            commands.draw(kFullscreenTriangleVertices);
        },
    });

    return result;
}

} // namespace yqlora
