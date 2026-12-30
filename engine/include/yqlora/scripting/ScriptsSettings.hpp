#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/Record.hpp"

#include <string>

namespace yqlora {

// Как компилируется модуль игры. Меняет только оптимизацию, отладочные
// сведения и проверки: библиотека времени выполнения всегда та же, что у
// движка. Флаги под компилятор выбирает проект SDK (game-project).
struct ScriptCompileOptions {
    bool optimize = true;
    // Строки кода в отладчике и в стеке падения.
    bool debugInfo = true;
    // assert в коде игры; выключены - определён NDEBUG.
    bool assertions = true;
    // Свои флаги компилятора через пробел, после выбранных галочками.
    std::string compilerFlags{};

    bool operator==(const ScriptCompileOptions&) const = default;
};

// Раздел Scripts настроек проекта: сборка модуля игры из папки scripts/ для
// редактора.
class YQLORA_API ScriptsSettings final : public SettingsSection {
public:
    YQLORA_TYPE(ScriptsSettings, SettingsSection)

    ScriptCompileOptions compiler{};
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::ScriptCompileOptions,
    field("optimize", &yqlora::ScriptCompileOptions::optimize),
    field("debugInfo", &yqlora::ScriptCompileOptions::debugInfo),
    field("assertions", &yqlora::ScriptCompileOptions::assertions),
    field("compilerFlags", &yqlora::ScriptCompileOptions::compilerFlags)
)
