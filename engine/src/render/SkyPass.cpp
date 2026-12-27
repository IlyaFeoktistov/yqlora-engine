#include "yqlora/render/SkyPass.hpp"

#include "yqlora/render/FrameFormats.hpp"
#include "yqlora/render/FullscreenProgram.hpp"
#include "yqlora/render/MaterialBinding.hpp"
#include "yqlora/render/PipelineCache.hpp"
#include "yqlora/render/ViewPass.hpp"

namespace yqlora {

namespace {

} // namespace

void drawSky(
    rhi::CommandList& commands,
    const RenderContext& context,
    const FrameData& frame,
    const EngineResources& resources
)
{
    if (!frame.environment.sky) {
        return;
    }
    const FrameMaterial& material = frame.materials[*frame.environment.sky];
    const rhi::Pipeline* pipeline = context.pipelines.get(material, MaterialPass::Sky, kHdrColorFormat, kDepthFormat);
    if (!pipeline) {
        return;
    }
    commands.bindPipeline(*pipeline);
    bindEngineResources(commands, *pipeline->desc().shader, resources);
    const std::size_t overrides = frame.environment.skyOverrides;
    bindMaterial(
        commands,
        context,
        *pipeline->desc().shader,
        material,
        overrides == DrawItem::kNoOverrides ? nullptr : &frame.overrides[overrides]
    );
    commands.draw(kFullscreenTriangleVertices);
}

} // namespace yqlora
