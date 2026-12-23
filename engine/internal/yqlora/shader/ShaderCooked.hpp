#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/rhi/Pipeline.hpp"

namespace yqlora {

// Готовая программа шейдера двоичной формой: SPIR-V обеих стадий и
// отражение. Её пишут ресурс шейдера (ShaderData) и набор шейдеров движка.
YQLORA_API void writeShaderDesc(const rhi::ShaderDesc& desc, ByteWriter& out);
YQLORA_API rhi::ShaderDesc readShaderDesc(ByteReader& in);

} // namespace yqlora
