#include "yqlora/ui/Margin.hpp"

namespace yqlora {

void Margin::setMarginMin(const Vec2& margin)
{
    m_marginMin = margin;
    invalidateLayout();
}

void Margin::setMarginMax(const Vec2& margin)
{
    m_marginMax = margin;
    invalidateLayout();
}

Vec2 Margin::contentMinimumSize() const
{
    Vec2 size(0.0f);
    forEachChildControl([&](Control& child) {
        size = glm::max(size, child.minimumSize());
    });

    return size + m_marginMin + m_marginMax;
}

void Margin::layoutChildren()
{
    const Rect inner{
        rect().position + m_marginMin,
        glm::max(rect().size - m_marginMin - m_marginMax, Vec2(0.0f)),
    };
    forEachChildControl([&](Control& child) {
        arrange(child, fittedRect(child, inner));
    });
}

} // namespace yqlora
