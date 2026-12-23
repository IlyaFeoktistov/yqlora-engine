#pragma once

#include "yqlora/core/Export.hpp"

#include <span>
#include <vector>

namespace yqlora {

// Часть ряда для distributeRow: ребёнок ряда или столбец таблицы.
struct RowPart {
    float minimum = 0.0f;
    // Забирает свободное место ряда вместе с другими такими же по ratio.
    bool expand = false;
    float ratio = 1.0f;
};

// Размеры частей ряда длины available: каждая не меньше своего минимума,
// свободное место делят растягивающиеся по ratio. Если места меньше суммы
// минимумов, части остаются минимальными и выходят за ряд.
YQLORA_API std::vector<float> distributeRow(std::span<const RowPart> parts, float available);

} // namespace yqlora
