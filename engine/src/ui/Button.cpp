#include "yqlora/ui/Button.hpp"

#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Промежуток между значком и текстом - доля кегля темы.
constexpr float kIconGap = 0.4f;

} // namespace

Button::Button(std::string name)
    : Control(std::move(name))
    , m_label(std::make_unique<TextBlock>())
{
    setPointerFilter(PointerFilter::Stop);
    setFocusable(true);
}

Button::~Button() = default;

void Button::setText(std::string text)
{
    m_text = std::move(text);
    invalidateLayout();
}

void Button::setToggled(bool toggled)
{
    m_toggled = toggled;
}

void Button::press()
{
    if (disabled()) {
        return;
    }
    if (m_toggleMode) {
        m_toggled = !m_toggled;
        onToggled.emit(m_toggled);
    }
    onPressed.emit();
}

const UiStyle& Button::currentStyle() const
{
    const UiState state = stateOf(*this);
    // Включённый переключатель выглядит нажатым, пока его не наведут и не выключат.
    const bool lookPressed = m_toggled && (state == UiState::Normal || state == UiState::Focused);

    return theme().style(stylePart(), lookPressed ? UiState::Pressed : state);
}

Vec2 Button::textSize() const
{
    const UiTheme& look = theme();
    const TextLayout* layout = m_label->layout(
        *this,
        {.text = m_text,
         .font = look.font.id,
         .size = look.fontSize,
         .color = Vec4(1.0f),
         .wrapWidth = 0.0f,
         .richText = false}
    );

    return layout ? layout->size : Vec2(0.0f);
}

void Button::drawLabel(UiDrawList& list, const Rect& rect, const Vec4& color, bool centered) const
{
    const UiTheme& look = theme();
    const TextLayout* layout = m_label->layout(
        *this,
        {.text = m_text,
         .font = look.font.id,
         .size = look.fontSize,
         .color = color,
         .wrapWidth = 0.0f,
         .richText = false}
    );
    if (layout) {
        drawText(list, *this, *layout, rect, Vec2(centered ? kHalf : 0.0f, kHalf));
    }
}

Vec2 Button::contentMinimumSize() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style(stylePart(), UiState::Normal);
    Vec2 content = textSize();
    if (m_icon.id != 0) {
        const float gap = content.x > 0.0f ? look.fontSize * kIconGap : 0.0f;
        content = {content.x + gap + look.fontSize, std::max(content.y, look.fontSize)};
    }

    return content + Vec2(style.padding.x + style.padding.z, style.padding.y + style.padding.w);
}

void Button::draw(UiDrawList& list) const
{
    const UiStyle& style = currentStyle();
    drawStyle(list, *this, rect(), style);
    const Rect content = contentRect(rect(), style);
    if (m_icon.id == 0) {
        drawLabel(list, content, style.textColor, true);

        return;
    }
    // Значок и текст вместе - посередине содержимого.
    const float side = theme().fontSize;
    const float text = textSize().x;
    const float gap = text > 0.0f ? side * kIconGap : 0.0f;
    const float left = content.center().x - (side + gap + text) * kHalf;
    const Rect icon{{left, content.center().y - side * kHalf}, Vec2(side)};
    drawStyle(list, *this, icon, {.color = style.textColor, .texture = m_icon});
    drawLabel(list, {{icon.max().x + gap, content.position.y}, {text, content.size.y}}, style.textColor, false);
}

bool Button::onPointerDown(MouseButton button, const Vec2& /*position*/)
{
    return button == MouseButton::Left;
}

void Button::onPointerUp(MouseButton button, const Vec2& /*position*/, bool inside)
{
    if (button == MouseButton::Left && inside) {
        press();
    }
}

bool Button::onUiAction(UiAction action)
{
    if (action != UiAction::Accept) {
        return false;
    }
    press();

    return true;
}

} // namespace yqlora
