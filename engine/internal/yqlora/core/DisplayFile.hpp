#pragma once

#include "yqlora/core/Display.hpp"
#include "yqlora/core/Export.hpp"

#include <nlohmann/json.hpp>

namespace yqlora {

// Выбор игрока (Display) для файла в папке данных пользователя и обратно;
// чего в файле нет или что в нём неверно - не выбрано.
YQLORA_API nlohmann::json displayChoiceToJson(const Display& display);
YQLORA_API void readDisplayChoice(Display& display, const nlohmann::json& json);

} // namespace yqlora
