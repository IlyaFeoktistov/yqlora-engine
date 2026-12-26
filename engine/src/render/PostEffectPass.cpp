#include "yqlora/render/PostEffectPass.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/render/EngineUniforms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/GpuTexture.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/UniformRing.hpp"
#include "yqlora/render/ViewPass.hpp"

#include <algorithm>

namespace yqlora {

namespace {

const FrameTexture kNoVelocity{.fallback = DefaultTexture::Black};

} // namespace

PostEffectPass::PostEffectPass(const RenderContext& context)
    : m_context(context)
    , m_linear(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
    , m_nearest(
          context.device.createSampler({.filter = rhi::Filter::Nearest, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

PostEffectPass::~PostEffectPass() = default;

RenderGraph::TextureId PostEffectPass::addTo(
    RenderGraph& graph,
    const FrameData& frame,
    PostEffectPoint point,
    const Inputs& inputs,
    const EngineResources& resources,
    std::optional<RenderGraph::TextureId> target
) const
{
    RenderGraph::TextureId current = inputs.color;
    const auto drawn = [point](const FramePostEffect& effect) {
        return effect.point == point && effect.intensity > 0.0f;
    };
    const auto count = static_cast<std::size_t>(std::ranges::count_if(frame.postEffects, drawn));
    std::size_t done = 0;
    for (const FramePostEffect& effect : frame.postEffects) {
        if (!drawn(effect)) {
            continue;
        }
        const rhi::TextureDesc& size = graph.desc(current);
        const bool last = ++done == count;
        const RenderGraph::TextureId next = last && target ? *target
                                                           : graph.create({
                                                                 .width = size.width,
                                                                 .height = size.height,
                                                                 .format = size.format,
                                                                 .usage = rhi::kColorTarget | rhi::kSampled,
                                                             });
        const UniformSlice post = m_context.uniforms.push(
            PostUniforms{
                .screenSize = Vec2(static_cast<float>(size.width), static_cast<float>(size.height)),
                .intensity = effect.intensity,
            }
        );
        std::vector<RenderGraph::TextureId> reads{current, inputs.depth};
        if (inputs.velocity) {
            reads.push_back(*inputs.velocity);
        }
        const rhi::Format format = size.format;
        graph.addPass({
            .name = "post effect",
            .color = {next, rhi::LoadOp::Load},
            .reads = std::move(reads),
            .record = [this, &frame, effect, current, inputs, post, format, resources](
                          rhi::CommandList& commands,
                          const RenderGraph& passes
                      ) {
                const FrameMaterial& material = frame.materials[effect.material];
                const rhi::Pipeline* pipeline = m_context.pipelines
                                                    .get(material, MaterialPass::Post, format, rhi::Format::None);
                if (!pipeline) {
                    return;
                }
                commands.bindPipeline(*pipeline);
                const rhi::Shader& shader = *pipeline->desc().shader;
                bindEngineResources(commands, shader, resources);
                bindMaterial(commands, m_context, shader, material, nullptr, [](std::string_view) {
                });
                const auto bind = [&](rhi::BindingSlot slot, const rhi::Texture& texture, const rhi::Sampler& sampler) {
                    if (shader.findBinding(slot)) {
                        commands.setTexture(slot.set, slot.binding, texture, sampler);
                    }
                };
                bind(kPostColorSlot, passes.texture(current), *m_linear);
                bind(kPostDepthSlot, passes.texture(inputs.depth), *m_nearest);
                bind(
                    kPostVelocitySlot,
                    inputs.velocity ? passes.texture(*inputs.velocity) : m_context.textures.texture(kNoVelocity),
                    *m_nearest
                );
                if (shader.findBinding(kPostBlock.slot)) {
                    setUniforms(commands, kPostBlock, post);
                }
                commands.draw(kFullscreenTriangleVertices);
            },
        });
        current = next;
    }

    return current;
}

} // namespace yqlora
