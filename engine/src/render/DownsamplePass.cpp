#include "yqlora/render/DownsamplePass.hpp"

#include "yqlora/render/EnginePrograms.hpp"
#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

#include <algorithm>
#include <string>

namespace yqlora {

namespace {

constexpr std::uint32_t kFullscreenTriangleVertices = 3;
constexpr rhi::BindingSlot kSourceSlot{kMaterialSet, 0};

} // namespace

DownsamplePass::DownsamplePass(const RenderContext& context)
    : m_shader(context.device.createShader(engineProgram(programs::kDownsample)))
    , m_pipeline(context.device.createPipeline({
          .shader = m_shader.get(),
          .depthTest = false,
          .depthWrite = false,
          .cull = rhi::CullMode::None,
          .colorFormat = kHdrColorFormat,
          .depthFormat = rhi::Format::None,
      }))
    // Отсчёты фильтра стоят между текселями: линейное чтение усредняет
    // четыре сразу. По краю - без повтора, ровный цвет у края не темнеет.
    , m_sampler(
          context.device.createSampler({.filter = rhi::Filter::Linear, .wrap = rhi::Wrap::Clamp, .mipmaps = false})
      )
{
}

DownsamplePass::~DownsamplePass() = default;

std::vector<RenderGraph::TextureId> DownsamplePass::addTo(
    RenderGraph& graph,
    RenderGraph::TextureId source,
    int levels
) const
{
    std::vector<RenderGraph::TextureId> chain;
    RenderGraph::TextureId from = source;
    int width = graph.desc(source).width;
    int height = graph.desc(source).height;
    while ((width > 1 || height > 1) && (levels == kAllLevels || static_cast<int>(chain.size()) < levels)) {
        width = std::max(1, width / 2);
        height = std::max(1, height / 2);
        const RenderGraph::TextureId to = graph.create({
            .width = width,
            .height = height,
            .format = kHdrColorFormat,
            .usage = rhi::kColorTarget | rhi::kSampled,
        });
        graph.addPass({
            .name = "downsample " + std::to_string(chain.size()),
            // Каждый пиксель перезаписывается, стирать незачем.
            .color = {to, rhi::LoadOp::Load},
            .reads = {from},
            .record = [this, from](rhi::CommandList& commands, const RenderGraph& passes) {
                commands.bindPipeline(*m_pipeline);
                commands.setTexture(kSourceSlot.set, kSourceSlot.binding, passes.texture(from), *m_sampler);
                commands.draw(kFullscreenTriangleVertices);
            },
        });
        chain.push_back(to);
        from = to;
    }

    return chain;
}

} // namespace yqlora
