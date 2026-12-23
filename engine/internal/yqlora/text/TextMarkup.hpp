#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Отрезок текста (байты UTF-8 от begin до end) со своим цветом и кеглем;
// nullopt - как у всего текста.
struct TextSpan {
    std::size_t begin = 0;
    std::size_t end = 0;
    std::optional<Vec4> color;
    std::optional<float> size;
};

// Текст без тегов и отрезки, где теги меняют вид. Отрезки не
// пересекаются, идут по порядку и покрывают весь текст.
struct MarkedText {
    std::string text;
    std::vector<TextSpan> spans;
};

// Текст как есть, одним отрезком.
YQLORA_API MarkedText plainText(std::string_view text);

// Теги форматирования: [color=#RRGGBB] или [color=#RRGGBBAA] (sRGB) и
// [size=N] (кегль в единицах холста), закрываются [/color] и [/size],
// вкладываются друг в друга. [[ - сама скобка. Неизвестный или неверный
// тег остаётся текстом, чтобы ошибку было видно.
YQLORA_API MarkedText parseMarkup(std::string_view text);

} // namespace yqlora
