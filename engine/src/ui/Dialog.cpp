#include "yqlora/ui/Dialog.hpp"

#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiScreen.hpp"
#include "yqlora/ui/UiScreens.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Заголовок крупнее текста.
constexpr float kTitleScale = 1.25f;
// Промежутки между частями и кнопками - доли кегля.
constexpr float kGapShare = 0.6f;

} // namespace

struct Dialog::Parts {
    Rect title;
    Rect text;
    std::vector<Rect> buttons;
};

Dialog::Dialog(std::string name)
    : Control(std::move(name))
    , m_titleBlock(std::make_unique<TextBlock>())
    , m_textBlock(std::make_unique<TextBlock>())
{
    setPointerFilter(PointerFilter::Stop);
    setFocusable(true);
    // Посередине родителя.
    rectTransform().setAnchorMin(Vec2(kHalf));
    rectTransform().setAnchorMax(Vec2(kHalf));
    rectTransform().setOffsetMin(-kDefaultDialogSize * kHalf);
    rectTransform().setOffsetMax(kDefaultDialogSize * kHalf);
}

Dialog::~Dialog() = default;

void Dialog::setTitle(std::string title)
{
    m_title = std::move(title);
    invalidateLayout();
}

void Dialog::setText(std::string text)
{
    m_text = std::move(text);
    invalidateLayout();
}

void Dialog::setButtons(std::vector<std::string> buttons)
{
    m_buttons = std::move(buttons);
    m_selected = std::clamp(m_selected, 0, std::max(static_cast<int>(m_buttons.size()) - 1, 0));
    invalidateLayout();
}

bool Dialog::show()
{
    UiCanvas* owner = canvas();
    UiScreens* screens = owner ? owner->getComponent<UiScreens>() : nullptr;
    if (!screens) {
        return false;
    }
    auto* screen = getComponent<UiScreen>();
    if (!screen) {
        screen = &addComponent<UiScreen>();
    }
    screen->setModal(true);
    screen->setFirstFocus({id()});
    m_selected = 0;
    screens->push(*this);

    return true;
}

void Dialog::close(int index)
{
    UiCanvas* owner = canvas();
    UiScreens* screens = owner ? owner->getComponent<UiScreens>() : nullptr;
    if (screens && screens->top() == this) {
        screens->pop();
    } else {
        setActive(false);
    }
    onClosed.emit(index);
}

Dialog::Parts Dialog::parts() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("Dialog", UiState::Normal);
    const UiStyle& button = look.style("Button", UiState::Normal);
    const Rect content = contentRect(rect(), style);
    const float gap = look.fontSize * kGapShare;
    Parts result;
    const TextLayout* title = m_titleBlock->layout(
        *this,
        {.text = m_title,
         .font = look.font.id,
         .size = look.fontSize * kTitleScale,
         .color = Vec4(1.0f),
         .wrapWidth = content.size.x,
         .richText = true}
    );
    const float titleHeight = title ? title->size.y : 0.0f;
    result.title = {content.position, {content.size.x, titleHeight}};
    while (m_buttonBlocks.size() < m_buttons.size()) {
        m_buttonBlocks.push_back(std::make_unique<TextBlock>());
    }
    const float buttonHeight = look.fontSize + button.padding.y + button.padding.w;
    float right = content.max().x;
    result.buttons.resize(m_buttons.size());
    for (std::size_t i = m_buttons.size(); i-- > 0;) {
        const TextLayout* label = m_buttonBlocks[i]->layout(
            *this,
            {.text = m_buttons[i],
             .font = look.font.id,
             .size = look.fontSize,
             .color = Vec4(1.0f),
             .wrapWidth = 0.0f,
             .richText = false}
        );
        const float width = (label ? label->size.x : 0.0f) + button.padding.x + button.padding.z;
        result.buttons[i] = {{right - width, content.max().y - buttonHeight}, {width, buttonHeight}};
        right -= width + gap;
    }
    const float textTop = result.title.max().y + (titleHeight > 0.0f ? gap : 0.0f);
    result.text = {
        {content.position.x, textTop},
        {content.size.x, std::max(content.max().y - buttonHeight - gap - textTop, 0.0f)}
    };

    return result;
}

Vec2 Dialog::contentMinimumSize() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("Dialog", UiState::Normal);
    const Parts layout = parts();
    float buttons = 0.0f;
    for (const Rect& button : layout.buttons) {
        buttons += button.size.x + look.fontSize * kGapShare;
    }
    const TextLayout* text = m_textBlock->layout(
        *this,
        {.text = m_text,
         .font = look.font.id,
         .size = look.fontSize,
         .color = Vec4(1.0f),
         .wrapWidth = layout.text.size.x,
         .richText = true}
    );
    const float height = layout.title.size.y + (text ? text->size.y : 0.0f)
                         + (layout.buttons.empty() ? 0.0f : layout.buttons.front().size.y)
                         + look.fontSize * kGapShare * 2.0f;

    return {buttons + style.padding.x + style.padding.z, height + style.padding.y + style.padding.w};
}

void Dialog::layoutChildren()
{
    Control::layoutChildren();
    // Текст переносится по ширине: другая ширина - другая высота.
    if (m_textBlock->wrapWidth() != parts().text.size.x) {
        invalidateLayout();
    }
}

void Dialog::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("Dialog", UiState::Normal);
    drawStyle(list, *this, rect(), style);
    const Parts layout = parts();
    const UiStyle& title = look.style("Dialog.title", UiState::Normal);
    if (const TextLayout* text = m_titleBlock->layout(
            *this,
            {.text = m_title,
             .font = look.font.id,
             .size = look.fontSize * kTitleScale,
             .color = title.textColor,
             .wrapWidth = layout.title.size.x,
             .richText = true}
        )) {
        drawText(list, *this, *text, layout.title, Vec2(0.0f));
    }
    if (const TextLayout* text = m_textBlock->layout(
            *this,
            {.text = m_text,
             .font = look.font.id,
             .size = look.fontSize,
             .color = style.textColor,
             .wrapWidth = layout.text.size.x,
             .richText = true}
        )) {
        drawText(list, *this, *text, layout.text, Vec2(0.0f));
    }
    for (std::size_t i = 0; i < layout.buttons.size(); ++i) {
        const auto index = static_cast<int>(i);
        UiState state = UiState::Normal;
        if (index == m_pressedButton) {
            state = UiState::Pressed;
        } else if (index == m_hoveredButton) {
            state = UiState::Hovered;
        } else if (index == m_selected && focused()) {
            state = UiState::Focused;
        }
        const UiStyle& button = look.style("Button", state);
        drawStyle(list, *this, layout.buttons[i], button);
        if (const TextLayout* label = m_buttonBlocks[i]->layout(
                *this,
                {.text = m_buttons[i],
                 .font = look.font.id,
                 .size = look.fontSize,
                 .color = button.textColor,
                 .wrapWidth = 0.0f,
                 .richText = false}
            )) {
            drawText(list, *this, *label, layout.buttons[i], Vec2(kHalf));
        }
    }
}

int Dialog::buttonAt(const Vec2& position) const
{
    const Parts layout = parts();
    for (std::size_t i = 0; i < layout.buttons.size(); ++i) {
        if (layout.buttons[i].contains(position)) {
            return static_cast<int>(i);
        }
    }

    return -1;
}

bool Dialog::onPointerDown(MouseButton button, const Vec2& position)
{
    m_pressedButton = button == MouseButton::Left ? buttonAt(position) : -1;

    return m_pressedButton >= 0;
}

void Dialog::onPointerUp(MouseButton /*button*/, const Vec2& position, bool inside)
{
    const int pressedButton = std::exchange(m_pressedButton, -1);
    if (inside && pressedButton >= 0 && buttonAt(position) == pressedButton) {
        close(pressedButton);
    }
}

void Dialog::onPointerMove(const Vec2& position)
{
    m_hoveredButton = buttonAt(position);
}

bool Dialog::onUiAction(UiAction action)
{
    const int last = static_cast<int>(m_buttons.size()) - 1;
    switch (action) {
    case UiAction::Left: m_selected = std::max(m_selected - 1, 0); return true;
    case UiAction::Right: m_selected = std::min(m_selected + 1, last); return true;
    case UiAction::Accept: close(m_selected); return true;
    case UiAction::Cancel: close(-1); return true;
    case UiAction::Up:
    case UiAction::Down: return true;
    }

    return false;
}

} // namespace yqlora
