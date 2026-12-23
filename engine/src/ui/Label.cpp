#include "yqlora/ui/Label.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/text/FontFace.hpp"
#include "yqlora/text/TextLayout.hpp"
#include "yqlora/ui/UiDrawList.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Кегль меньше этого текст не рисует, а деление на него не взрывается.
constexpr float kMinFontSize = 0.5f;
constexpr float kHalf = 0.5f;

float alignShare(TextAlign align)
{
    switch (align) {
    case TextAlign::Center: return kHalf;
    case TextAlign::Right: return 1.0f;
    case TextAlign::Left: break;
    }

    return 0.0f;
}

float alignShare(TextVerticalAlign align)
{
    switch (align) {
    case TextVerticalAlign::Center: return kHalf;
    case TextVerticalAlign::Bottom: return 1.0f;
    case TextVerticalAlign::Top: break;
    }

    return 0.0f;
}

} // namespace

struct Label::Cache {
    std::string shown;
    ResourceId font = 0;
    // Номера открытия шрифтов цепочки: шрифт перезагрузили - текст другой.
    std::vector<std::uint64_t> faces;
    float size = 0.0f;
    Vec4 color{0.0f};
    float width = 0.0f;
    bool richText = false;
    TextLayout layout;
};

Label::Label(std::string name)
    : Control(std::move(name))
{
}

Label::~Label() = default;

void Label::setText(std::string text)
{
    m_text = std::move(text);
    invalidateLayout();
}

void Label::setFont(ResourceRef font)
{
    m_font = font;
    invalidateLayout();
}

void Label::setFontSize(float size)
{
    m_fontSize = std::max(size, kMinFontSize);
    invalidateLayout();
}

void Label::setWrap(bool wrap)
{
    m_wrap = wrap;
    invalidateLayout();
}

void Label::setRichText(bool richText)
{
    m_richText = richText;
    invalidateLayout();
}

void Label::setTranslate(bool translate)
{
    m_translate = translate;
    invalidateLayout();
}

std::string Label::shownText() const
{
    return m_translate ? tr(m_text) : m_text;
}

Vec2 Label::textSize() const
{
    return m_cache ? m_cache->layout.size : Vec2(0.0f);
}

const TextLayout* Label::textLayout(float width) const
{
    if (!scene()) {
        return nullptr;
    }
    FontCache& fonts = scene()->services().fonts();
    const std::string shown = shownText();
    std::vector<std::uint64_t> faces;
    for (const FontFace* face : fonts.chain(m_font.id)) {
        faces.push_back(face->serial());
    }
    if (m_cache && m_cache->shown == shown && m_cache->font == m_font.id && m_cache->faces == faces
        && m_cache->size == m_fontSize && m_cache->color == m_color && m_cache->width == width
        && m_cache->richText == m_richText) {
        return &m_cache->layout;
    }
    if (!m_cache) {
        m_cache = std::make_unique<Cache>();
    }
    const TextStyle style{.font = m_font.id, .size = m_fontSize, .color = m_color};
    m_cache->layout = layoutText(fonts, style, m_richText ? parseMarkup(shown) : plainText(shown), width);
    m_cache->shown = shown;
    m_cache->font = m_font.id;
    m_cache->faces = std::move(faces);
    m_cache->size = m_fontSize;
    m_cache->color = m_color;
    m_cache->width = width;
    m_cache->richText = m_richText;

    return &m_cache->layout;
}

Vec2 Label::contentMinimumSize() const
{
    // С переносом ширина - та, что дала прошлая раскладка; если она
    // изменится, layoutChildren попросит разложить ещё раз.
    const TextLayout* layout = textLayout(m_wrap ? rect().size.x : 0.0f);
    if (!layout) {
        return Vec2(0.0f);
    }

    return m_wrap ? Vec2(0.0f, layout->size.y) : layout->size;
}

void Label::layoutChildren()
{
    Control::layoutChildren();
    if (m_wrap && m_cache && m_cache->width != rect().size.x) {
        invalidateLayout();
    }
}

void Label::draw(UiDrawList& list) const
{
    const TextLayout* layout = textLayout(m_wrap ? rect().size.x : 0.0f);
    if (!layout || layout->glyphs.empty()) {
        return;
    }
    FontCache& fonts = scene()->services().fonts();
    const ResourceId atlas = fonts.atlasTexture();
    const float top = rect().position.y + (rect().size.y - layout->size.y) * alignShare(m_verticalAlign);
    for (const PlacedGlyph& placed : layout->glyphs) {
        const AtlasGlyph& glyph = fonts.glyph(*placed.face, placed.glyph);
        if (glyph.empty()) {
            continue;
        }
        const float lineWidth = layout->lines[placed.line].width;
        const float left = rect().position.x + (rect().size.x - lineWidth) * alignShare(m_align);
        const Vec2 pen = Vec2(left, top) + placed.pen;
        // Прямоугольник глифа в em вокруг пера: ось Y в нём вверх.
        const Rect quad{
            pen + Vec2(glyph.plane.x, -glyph.plane.w) * placed.size,
            Vec2(glyph.plane.z - glyph.plane.x, glyph.plane.w - glyph.plane.y) * placed.size,
        };
        const Rect pixels{
            Vec2(static_cast<float>(glyph.x), static_cast<float>(glyph.y)),
            Vec2(static_cast<float>(glyph.width), static_cast<float>(glyph.height)),
        };
        list.addGlyph(quad, pixels, placed.color, atlas);
    }
}

} // namespace yqlora
