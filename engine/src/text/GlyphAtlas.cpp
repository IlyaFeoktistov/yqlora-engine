#include "yqlora/text/GlyphAtlas.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/text/FontFace.hpp"

#include <msdfgen.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace yqlora {

namespace {

constexpr int kChannels = 4;
constexpr float kMaxByte = 255.0f;
// Пиксель между глифами: соседи не попадают в выборку друг друга.
constexpr int kGap = 1;
// Порог угла, после которого ребро контура считается углом (радианы), как
// советует msdfgen.
constexpr double kCornerAngle = 3.0;

std::uint8_t toByte(float value)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * kMaxByte));
}

} // namespace

GlyphAtlas::GlyphAtlas()
{
    m_texture.width = kWidth;
    m_texture.height = kInitialHeight;
    // Поле расстояний - данные, а не цвет; мипы смешали бы соседние глифы.
    m_texture.sampling = {
        .colorSpace = ColorSpace::Linear,
        .filter = TextureFilter::Linear,
        .wrap = TextureWrap::Clamp,
        .mipmaps = false,
    };
    m_texture.pixels.assign(static_cast<std::size_t>(kWidth * kInitialHeight * kChannels), 0);
}

const AtlasGlyph& GlyphAtlas::glyph(const FontFace& face, unsigned glyph)
{
    const auto key = std::pair{face.serial(), glyph};
    if (const auto found = m_glyphs.find(key); found != m_glyphs.end()) {
        return found->second;
    }
    AtlasGlyph& result = m_glyphs[key];
    msdfgen::Shape shape;
    if (!face.glyphShape(glyph, shape) || shape.contours.empty()) {
        return result;
    }
    shape.normalize();
    msdfgen::edgeColoringInkTrap(shape, kCornerAngle);
    double left = 0.0;
    double bottom = 0.0;
    double right = 0.0;
    double top = 0.0;
    shape.bound(left, bottom, right, top);

    // Поле расстояний выходит за контур на половину своей ширины.
    const double scale = kEmSize;
    const double padding = std::ceil(kDistanceRange / 2.0);
    const double originX = std::floor(left * scale) - padding;
    const double originY = std::floor(bottom * scale) - padding;
    const int width = static_cast<int>(std::ceil(right * scale) + padding - originX);
    const int height = static_cast<int>(std::ceil(top * scale) + padding - originY);
    int x = 0;
    int y = 0;
    // TODO: атлас не освобождает глифы: шрифт, открытый заново, и редкие
    // символы копятся до kMaxHeight. Нужно вытеснение давно не рисованных
    // глифов со сборкой атласа заново.
    if (!place(width, height, x, y)) {
        if (!m_fullReported) {
            log::warn("The glyph atlas of the player interface is full, new glyphs are not drawn");
            m_fullReported = true;
        }

        return result;
    }

    msdfgen::Bitmap<float, kChannels> bitmap(width, height);
    const msdfgen::Projection projection(msdfgen::Vector2(scale), msdfgen::Vector2(-originX / scale, -originY / scale));
    msdfgen::generateMTSDF(bitmap, shape, projection, msdfgen::Range(kDistanceRange / scale));
    // Строки msdfgen идут снизу вверх, строки атласа - сверху вниз.
    for (int row = 0; row < height; ++row) {
        const int atlasRow = y + height - 1 - row;
        for (int column = 0; column < width; ++column) {
            const float* source = bitmap(column, row);
            std::uint8_t* target = &m_texture
                                        .pixels[static_cast<std::size_t>((atlasRow * kWidth + x + column) * kChannels)];
            for (int channel = 0; channel < kChannels; ++channel) {
                target[channel] = toByte(source[channel]);
            }
        }
    }
    ++m_revision;
    result = {
        .x = x,
        .y = y,
        .width = width,
        .height = height,
        .plane = Vec4(
            static_cast<float>(originX / scale),
            static_cast<float>(originY / scale),
            static_cast<float>((originX + width) / scale),
            static_cast<float>((originY + height) / scale)
        ),
    };

    return result;
}

bool GlyphAtlas::place(int width, int height, int& x, int& y)
{
    if (width + kGap > kWidth) {
        return false;
    }
    if (m_shelfX + width + kGap > kWidth) {
        m_shelfY += m_shelfHeight;
        m_shelfX = 0;
        m_shelfHeight = 0;
    }
    while (m_shelfY + height + kGap > m_texture.height) {
        if (m_texture.height >= kMaxHeight) {
            return false;
        }
        grow();
    }
    x = m_shelfX;
    y = m_shelfY;
    m_shelfX += width + kGap;
    m_shelfHeight = std::max(m_shelfHeight, height + kGap);

    return true;
}

void GlyphAtlas::grow()
{
    // Ширина та же, строки добавляются снизу: пиксели лежащих глифов не двигаются.
    m_texture.height *= 2;
    m_texture.pixels.resize(static_cast<std::size_t>(kWidth * m_texture.height * kChannels), 0);
    ++m_revision;
}

} // namespace yqlora
