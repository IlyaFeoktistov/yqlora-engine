#pragma once

#include "yqlora/core/Export.hpp"

namespace yqlora {

class UiDrawList;
class UiSystem;

// Рисует интерфейс сцены в list: активные холсты по возрастанию order,
// элементы каждого - по порядку дерева, родитель под детьми. Раскладка
// должна быть свежей (UiSystem::layout).
YQLORA_API void drawUi(const UiSystem& system, UiDrawList& list);

} // namespace yqlora
