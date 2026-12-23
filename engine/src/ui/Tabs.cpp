#include "yqlora/ui/Tabs.hpp"

#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;

} // namespace

Tabs::Tabs(std::string name)
    : Container(std::move(name))
{
    setPointerFilter(PointerFilter::Pass);
    setFocusable(true);
}

Tabs::~Tabs() = default;

std::vector<Control*> Tabs::pages() const
{
    std::vector<Control*> result;
    for (const auto& child : children()) {
        if (auto* page = dynamic_cast<Control*>(child.get())) {
            result.push_back(page);
        }
    }

    return result;
}

void Tabs::setCurrent(int index)
{
    show(index, false);
}

void Tabs::show(int index, bool notify)
{
    const std::vector<Control*> all = pages();
    if (all.empty()) {
        m_current = 0;

        return;
    }
    const int clamped = std::clamp(index, 0, static_cast<int>(all.size()) - 1);
    const bool changed = clamped != m_current;
    m_current = clamped;
    for (std::size_t i = 0; i < all.size(); ++i) {
        all[i]->setActive(static_cast<int>(i) == m_current);
    }
    invalidateLayout();
    if (changed && notify) {
        onTabChanged.emit(m_current);
    }
}

float Tabs::barHeight() const
{
    const UiTheme& look = theme();
    const UiStyle& tab = look.style("Tabs.tab", UiState::Normal);

    return look.fontSize + tab.padding.y + tab.padding.w;
}

std::vector<Rect> Tabs::tabRects() const
{
    const UiTheme& look = theme();
    const UiStyle& tab = look.style("Tabs.tab", UiState::Normal);
    const std::vector<Control*> all = pages();
    while (m_titles.size() < all.size()) {
        m_titles.push_back(std::make_unique<TextBlock>());
    }
    std::vector<Rect> rects;
    float left = rect().position.x;
    for (std::size_t i = 0; i < all.size(); ++i) {
        const TextLayout* layout = m_titles[i]->layout(
            *this,
            {.text = all[i]->name(),
             .font = look.font.id,
             .size = look.fontSize,
             .color = tab.textColor,
             .wrapWidth = 0.0f,
             .richText = false}
        );
        const float width = (layout ? layout->size.x : 0.0f) + tab.padding.x + tab.padding.z;
        rects.push_back({{left, rect().position.y}, {width, barHeight()}});
        left += width;
    }

    return rects;
}

Vec2 Tabs::contentMinimumSize() const
{
    Vec2 page(0.0f);
    for (const Control* child : pages()) {
        page = glm::max(page, child->minimumSize());
    }
    float bar = 0.0f;
    for (const Rect& tab : tabRects()) {
        bar += tab.size.x;
    }

    return {std::max(page.x, bar), page.y + barHeight()};
}

void Tabs::layoutChildren()
{
    // Новые страницы появились: видна только текущая.
    const std::vector<Control*> all = pages();
    for (std::size_t i = 0; i < all.size(); ++i) {
        all[i]->setActive(static_cast<int>(i) == m_current);
    }
    const float bar = barHeight();
    const Rect page{{rect().position.x, rect().position.y + bar}, {rect().size.x, std::max(rect().size.y - bar, 0.0f)}};
    forEachChildControl([&](Control& child) {
        arrange(child, fittedRect(child, page));
    });
}

void Tabs::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    drawStyle(list, *this, {rect().position, {rect().size.x, barHeight()}}, look.style("Tabs.bar", stateOf(*this)));
    const std::vector<Rect> rects = tabRects();
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const auto index = static_cast<int>(i);
        UiState state = UiState::Normal;
        if (index == m_current) {
            state = UiState::Pressed;
        } else if (index == m_hoveredTab) {
            state = UiState::Hovered;
        }
        const UiStyle& style = look.style("Tabs.tab", state);
        drawStyle(list, *this, rects[i], style);
        const TextLayout* layout = m_titles[i]->layout(
            *this,
            {.text = pages()[i]->name(),
             .font = look.font.id,
             .size = look.fontSize,
             .color = style.textColor,
             .wrapWidth = 0.0f,
             .richText = false}
        );
        if (layout) {
            drawText(list, *this, *layout, rects[i], Vec2(kHalf));
        }
    }
}

bool Tabs::onPointerDown(MouseButton button, const Vec2& position)
{
    if (button != MouseButton::Left) {
        return false;
    }
    const std::vector<Rect> rects = tabRects();
    for (std::size_t i = 0; i < rects.size(); ++i) {
        if (rects[i].contains(position)) {
            show(static_cast<int>(i), true);

            return true;
        }
    }

    return false;
}

void Tabs::onPointerMove(const Vec2& position)
{
    m_hoveredTab = -1;
    const std::vector<Rect> rects = tabRects();
    for (std::size_t i = 0; i < rects.size(); ++i) {
        if (rects[i].contains(position)) {
            m_hoveredTab = static_cast<int>(i);
        }
    }
}

bool Tabs::onUiAction(UiAction action)
{
    if (action != UiAction::Left && action != UiAction::Right) {
        return false;
    }
    const int next = m_current + (action == UiAction::Right ? 1 : -1);
    if (next < 0 || next >= static_cast<int>(pages().size())) {
        return false;
    }
    show(next, true);

    return true;
}

} // namespace yqlora
