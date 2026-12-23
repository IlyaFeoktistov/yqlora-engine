#include "yqlora/ui/ProgressBar.hpp"

#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Высота полосы - доля кегля темы.
constexpr float kBarHeightShare = 0.4f;

} // namespace

float ProgressBar::fraction() const
{
    return m_max > m_min ? std::clamp((m_value - m_min) / (m_max - m_min), 0.0f, 1.0f) : 0.0f;
}

Vec2 ProgressBar::contentMinimumSize() const
{
    return {0.0f, theme().fontSize * kBarHeightShare};
}

void ProgressBar::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    drawStyle(list, *this, rect(), look.style("ProgressBar.track", UiState::Normal));
    if (fraction() > 0.0f) {
        drawStyle(
            list,
            *this,
            {rect().position, {rect().size.x * fraction(), rect().size.y}},
            look.style("ProgressBar.fill", UiState::Normal)
        );
    }
}

} // namespace yqlora
