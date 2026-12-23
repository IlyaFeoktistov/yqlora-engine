#include "yqlora/ui/Dropdown.hpp"

#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Стрелка - в кегль темы, через промежуток в половину кегля от текста.
constexpr float kArrowGap = 0.5f;

UiInputSystem* inputOf(const Node& node)
{
    return node.scene() ? node.scene()->system<UiInputSystem>() : nullptr;
}

} // namespace

Dropdown::Dropdown(std::string name)
    : Control(std::move(name))
    , m_text(std::make_unique<TextBlock>())
{
    setPointerFilter(PointerFilter::Stop);
    setFocusable(true);
}

Dropdown::~Dropdown() = default;

void Dropdown::setItems(std::vector<std::string> items)
{
    m_items = std::move(items);
    if (m_selected >= static_cast<int>(m_items.size())) {
        m_selected = -1;
    }
    invalidateLayout();
}

void Dropdown::setSelected(int index)
{
    m_selected = index >= 0 && index < static_cast<int>(m_items.size()) ? index : -1;
}

std::string Dropdown::selectedItem() const
{
    return m_selected >= 0 ? m_items[static_cast<std::size_t>(m_selected)] : std::string();
}

void Dropdown::openList()
{
    UiInputSystem* input = inputOf(*this);
    if (m_items.empty() || disabled() || !input) {
        return;
    }
    grabFocus();
    m_open = true;
    m_highlight = std::max(m_selected, 0);
    input->openPopup(*this);
}

void Dropdown::closeList()
{
    if (!m_open) {
        return;
    }
    m_open = false;
    if (UiInputSystem* input = inputOf(*this); input && input->popup() == this) {
        input->closePopup();
    }
}

void Dropdown::onPopupClosed()
{
    m_open = false;
}

void Dropdown::choose(int index)
{
    closeList();
    if (index < 0 || index >= static_cast<int>(m_items.size())) {
        return;
    }
    m_selected = index;
    onSelected.emit(index);
}

Vec2 Dropdown::textSize(const std::string& text) const
{
    TextBlock block;
    const UiTheme& look = theme();
    const TextLayout* layout = block.layout(
        *this,
        {.text = text,
         .font = look.font.id,
         .size = look.fontSize,
         .color = Vec4(1.0f),
         .wrapWidth = 0.0f,
         .richText = false}
    );

    return layout ? layout->size : Vec2(0.0f);
}

float Dropdown::itemHeight() const
{
    const UiTheme& look = theme();
    const UiStyle& item = look.style("Dropdown.item", UiState::Normal);

    return look.fontSize + item.padding.y + item.padding.w;
}

Rect Dropdown::listRect() const
{
    const float height = itemHeight() * static_cast<float>(m_items.size());

    return {{rect().position.x, rect().max().y}, {rect().size.x, height}};
}

int Dropdown::itemAt(const Vec2& position) const
{
    const Rect list = listRect();
    if (!list.contains(position)) {
        return -1;
    }

    return std::clamp(
        static_cast<int>((position.y - list.position.y) / itemHeight()),
        0,
        static_cast<int>(m_items.size()) - 1
    );
}

Vec2 Dropdown::contentMinimumSize() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("Dropdown", UiState::Normal);
    float widest = 0.0f;
    for (const std::string& item : m_items) {
        widest = std::max(widest, textSize(item).x);
    }
    const float arrow = look.fontSize * (1.0f + kArrowGap);

    return {widest + arrow + style.padding.x + style.padding.z, look.fontSize + style.padding.y + style.padding.w};
}

void Dropdown::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("Dropdown", m_open ? UiState::Pressed : stateOf(*this));
    drawStyle(list, *this, rect(), style);
    const Rect content = contentRect(rect(), style);
    const float side = look.fontSize;
    const TextLayout* layout = m_text->layout(
        *this,
        {.text = selectedItem(),
         .font = look.font.id,
         .size = look.fontSize,
         .color = style.textColor,
         .wrapWidth = 0.0f,
         .richText = false}
    );
    if (layout) {
        drawText(list, *this, *layout, {content.position, {content.size.x - side, content.size.y}}, Vec2(0.0f, kHalf));
    }
    const Rect arrow{{content.max().x - side, content.center().y - side * kHalf}, Vec2(side)};
    drawStyle(list, *this, arrow, {.color = style.textColor, .texture = {builtin::kUiArrowTexture}});
}

void Dropdown::drawOverlay(UiDrawList& list) const
{
    if (!m_open) {
        return;
    }
    const UiTheme& look = theme();
    drawStyle(list, *this, listRect(), look.style("Dropdown.list", UiState::Normal));
    const float height = itemHeight();
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        const auto index = static_cast<int>(i);
        const UiState state = index == m_highlight ? UiState::Hovered : UiState::Normal;
        const UiStyle& style = look.style("Dropdown.item", state);
        const Rect row{
            {listRect().position.x, listRect().position.y + height * static_cast<float>(i)},
            {rect().size.x, height}
        };
        drawStyle(list, *this, row, style);
        TextBlock block;
        if (const TextLayout* layout = block.layout(
                *this,
                {.text = m_items[i],
                 .font = look.font.id,
                 .size = look.fontSize,
                 .color = style.textColor,
                 .wrapWidth = 0.0f,
                 .richText = false}
            )) {
            drawText(list, *this, *layout, contentRect(row, style), Vec2(0.0f, kHalf));
        }
    }
}

bool Dropdown::onPointerDown(MouseButton button, const Vec2& /*position*/)
{
    return button == MouseButton::Left;
}

void Dropdown::onPointerUp(MouseButton button, const Vec2& /*position*/, bool inside)
{
    if (button == MouseButton::Left && inside) {
        openList();
    }
}

bool Dropdown::onPopupPointerDown(MouseButton button, const Vec2& position)
{
    if (button != MouseButton::Left) {
        return true;
    }
    const int index = itemAt(position);
    if (index >= 0) {
        choose(index);

        return true;
    }
    // По самому полю - закрыть, мимо - тоже: в обоих случаях окна нет.
    return false;
}

void Dropdown::onPopupPointerMove(const Vec2& position)
{
    if (const int index = itemAt(position); index >= 0) {
        m_highlight = index;
    }
}

bool Dropdown::onUiAction(UiAction action)
{
    if (!m_open) {
        if (action == UiAction::Accept) {
            openList();

            return true;
        }

        return false;
    }
    const int last = static_cast<int>(m_items.size()) - 1;
    switch (action) {
    case UiAction::Up: m_highlight = std::max(m_highlight - 1, 0); return true;
    case UiAction::Down: m_highlight = std::min(m_highlight + 1, last); return true;
    case UiAction::Accept: choose(m_highlight); return true;
    case UiAction::Cancel: closeList(); return true;
    case UiAction::Left:
    case UiAction::Right: return true;
    }

    return false;
}

} // namespace yqlora
