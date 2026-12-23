#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/text/TextMarkup.hpp"

#include <cstddef>
#include <vector>

namespace yqlora {

class FontCache;
class FontFace;

// Вид текста без тегов: шрифт (с его запасными), кегль - высота em в
// единицах холста - и цвет в sRGB.
struct TextStyle {
    ResourceId font = 0;
    float size = 0.0f;
    Vec4 color{1.0f};
};

// Глиф на своём месте: точка пера на базовой линии от левого верхнего угла
// текста (ось Y вниз), кегль и цвет его отрезка.
struct PlacedGlyph {
    const FontFace* face = nullptr;
    unsigned glyph = 0;
    Vec2 pen{0.0f};
    float size = 0.0f;
    Vec4 color{1.0f};
    std::size_t line = 0;
    // Байт текста (без тегов), с которого начинается кластер глифа.
    std::size_t cluster = 0;
};

struct TextLine {
    // Ширина без пробелов в конце строки.
    float width = 0.0f;
    float top = 0.0f;
    float baseline = 0.0f;
    float height = 0.0f;
};

// Разложенный текст: глифы по строкам слева направо, выравнивание по
// строкам делает тот, кто рисует (по TextLine::width).
struct TextLayout {
    std::vector<PlacedGlyph> glyphs;
    std::vector<TextLine> lines;
    Vec2 size{0.0f};
};

// Формирует и раскладывает text: символ берётся из первого шрифта цепочки
// (FontCache::chain), где он есть; строки рвутся на "\n" и, если wrapWidth
// больше нуля, после пробелов так, чтобы строка помещалась в wrapWidth
// (слово длиннее строки рвётся посреди).
YQLORA_API TextLayout layoutText(FontCache& fonts, const TextStyle& style, const MarkedText& text, float wrapWidth);

} // namespace yqlora
