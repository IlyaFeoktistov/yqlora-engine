#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"

namespace yqlora {

// Компилирует все программы проходов (enginePrograms) и встроенные шейдеры
// (builtinShaders) в набор; std::runtime_error со всеми сообщениями, если
// какой-то не собрался. Это делает сборка движка (yqlora-shader-cook).
YQLORA_API EngineShaderPack cookEngineShaderPack();

} // namespace yqlora
