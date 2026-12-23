#include "yqlora/ui/Scroll.hpp"

#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Толщина полосы прокрутки и её отступ от края - доли кегля темы.
constexpr float kBarShare = 0.25f;
constexpr float kBarMarginShare = 0.1f;

} // namespace

Scroll::Scroll(std::string name)
    : Container(std::move(name))
{
    setPointerFilter(PointerFilter::Stop);
    setClipChildren(true);
}

void Scroll::setHorizontal(bool scrolls)
{
    m_horizontal = scrolls;
    invalidateLayout();
}

void Scroll::setVertical(bool scrolls)
{
    m_vertical = scrolls;
    invalidateLayout();
}

Vec2 Scroll::maxOffset() const
{
    return glm::max(m_content - rect().size, Vec2(0.0f));
}

void Scroll::setOffset(const Vec2& offset)
{
    const Vec2 clamped = glm::clamp(offset, Vec2(0.0f), maxOffset());
    if (clamped != m_offset) {
        m_offset = clamped;
        invalidateLayout();
        onScrolled.emit(m_offset);
    }
}

void Scroll::layoutChildren()
{
    m_content = rect().size;
    forEachChildControl([&](Control& child) {
        Vec2 size = child.minimumSize();
        size.x = m_horizontal ? std::max(size.x, rect().size.x) : rect().size.x;
        size.y = m_vertical ? std::max(size.y, rect().size.y) : rect().size.y;
        m_content = glm::max(m_content, size);
        arrange(child, {rect().position - m_offset, size});
    });
    // Содержимое уменьшилось: сдвиг не дальше нового предела, без события -
    // это не прокрутка, а раскладка.
    m_offset = glm::clamp(m_offset, Vec2(0.0f), maxOffset());
}

bool Scroll::onWheel(float delta)
{
    const Vec2 before = m_offset;
    // Колесо от себя - вверх по содержимому.
    const Vec2 step = m_vertical ? Vec2(0.0f, -delta * kScrollWheelStep) : Vec2(-delta * kScrollWheelStep, 0.0f);
    setOffset(m_offset + step);

    return m_offset != before;
}

void Scroll::drawOverChildren(UiDrawList& list) const
{
    const UiTheme& look = theme();
    const UiStyle& bar = look.style("Scroll.bar", stateOf(*this));
    const float thickness = look.fontSize * kBarShare;
    const float margin = look.fontSize * kBarMarginShare;
    const Vec2 limit = maxOffset();
    if (m_vertical && limit.y > 0.0f) {
        const float share = rect().size.y / m_content.y;
        const float length = rect().size.y * share;
        const float top = rect().position.y + (rect().size.y - length) * (m_offset.y / limit.y);
        drawStyle(list, *this, {{rect().max().x - thickness - margin, top}, {thickness, length}}, bar);
    }
    if (m_horizontal && limit.x > 0.0f) {
        const float share = rect().size.x / m_content.x;
        const float length = rect().size.x * share;
        const float left = rect().position.x + (rect().size.x - length) * (m_offset.x / limit.x);
        drawStyle(list, *this, {{left, rect().max().y - thickness - margin}, {length, thickness}}, bar);
    }
}

} // namespace yqlora
