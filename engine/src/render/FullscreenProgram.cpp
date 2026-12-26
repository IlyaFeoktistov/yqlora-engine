#include "yqlora/render/FullscreenProgram.hpp"

#include "yqlora/render/ViewPass.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"

namespace yqlora {

FullscreenProgram::FullscreenProgram(
    const RenderContext& context,
    std::string_view program,
    rhi::Format color,
    std::span<const UniformLayout* const> layouts
)
    : shader(context.device.createShader(engineProgram(program, layouts)))
    , pipeline(context.device.createPipeline({
          .shader = shader.get(),
          .depthTest = false,
          .depthWrite = false,
          .cull = rhi::CullMode::None,
          .colorFormat = color,
          .depthFormat = rhi::Format::None,
      }))
{
}

} // namespace yqlora
