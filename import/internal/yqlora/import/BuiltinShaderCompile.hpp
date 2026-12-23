#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/shader/BuiltinShaders.hpp"

namespace yqlora {

// Компилирует встроенный шейдер (при сборке движка, yqlora-shader-cook). Его
// ошибка - ошибка сборки движка, поэтому std::runtime_error со всеми
// сообщениями. Движок берёт готовый из набора (engineBuiltinShader).
YQLORA_IMPORT_API ShaderData compileBuiltinShader(const BuiltinShader& shader);

} // namespace yqlora
