#include "yqlora/ui/Label.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/TextBlock.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Кегль меньше этого текст не рисует, а деление на него не взрывается.
constexpr float kMinFontSize = 0.5f;
using math::kHalf;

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

Label::Label(std::string name)
    : Control(std::move(name))
    , m_block(std::make_unique<TextBlock>())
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
    if (!m_translate) {
        return m_text;
    }
    const Scene* owner = scene();

    return owner ? owner->services().language().translate(m_text) : tr(m_text);
}

Vec2 Label::textSize() const
{
    return m_block->size();
}

const TextLayout* Label::textLayout(float width) const
{
    return m_block->layout(
        *this,
        {
            .text = shownText(),
            .font = m_font.id,
            .size = m_fontSize,
            .color = m_color,
            .wrapWidth = width,
            .richText = m_richText,
        }
    );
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
    if (m_wrap && m_block->wrapWidth() != rect().size.x) {
        invalidateLayout();
    }
}

void Label::draw(UiDrawList& list) const
{
    if (const TextLayout* layout = textLayout(m_wrap ? rect().size.x : 0.0f)) {
        drawText(list, *this, *layout, rect(), Vec2(alignShare(m_align), alignShare(m_verticalAlign)));
    }
}

} // namespace yqlora
