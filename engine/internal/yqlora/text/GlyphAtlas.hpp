#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/render/TextureData.hpp"

#include <cstdint>
#include <map>
#include <utility>

namespace yqlora {

class FontFace;

// Глиф в атласе: его пиксели и прямоугольник вокруг точки пера в долях em
// (левый, нижний, правый, верхний; ось Y вверх от базовой линии), в
// который эти пиксели ложатся. Пустой глиф (пробел) пикселей не имеет.
struct AtlasGlyph {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    Vec4 plane{0.0f};

    bool empty() const
    {
        return width == 0 || height == 0;
    }
};

// Глифы всех шрифтов в одной текстуре многоканальных полей расстояний
// (MTSDF: в RGB - поле по рёбрам, в альфе - обычное): из неё текст резкий
// при любом размере. Глифы ложатся полками сверху вниз; когда места нет,
// текстура вдвое растёт вниз, а лежащие глифы остаются на своих пикселях.
class YQLORA_API GlyphAtlas {
public:
    static constexpr int kWidth = 1024;
    static constexpr int kInitialHeight = 256;
    static constexpr int kMaxHeight = 8192;
    // Пикселей атласа на em и ширина поля расстояний в пикселях атласа.
    static constexpr float kEmSize = 48.0f;
    static constexpr float kDistanceRange = 6.0f;

    GlyphAtlas();

    // Глиф glyph шрифта face: из атласа или нарисованный сейчас. Если
    // атлас заполнен до kMaxHeight, глиф пустой.
    const AtlasGlyph& glyph(const FontFace& face, unsigned glyph);

    // Текстура атласа; меняется вместе с revision.
    const TextureData& texture() const
    {
        return m_texture;
    }

    std::uint64_t revision() const
    {
        return m_revision;
    }

    std::size_t glyphCount() const
    {
        return m_glyphs.size();
    }

private:
    // Место под прямоугольник width x height; false - атлас заполнен.
    bool place(int width, int height, int& x, int& y);
    void grow();

    TextureData m_texture;
    std::uint64_t m_revision = 1;
    // Ключ - номер открытия шрифта (FontFace::serial) и глиф.
    std::map<std::pair<std::uint64_t, unsigned>, AtlasGlyph> m_glyphs;
    int m_shelfX = 0;
    int m_shelfY = 0;
    int m_shelfHeight = 0;
    bool m_fullReported = false;
};

} // namespace yqlora
