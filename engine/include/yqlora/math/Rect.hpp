#pragma once

#include "yqlora/math/Math.hpp"

namespace yqlora {

// Прямоугольник по осям: левый верхний угол и размер. Ось Y смотрит вниз,
// как у экрана.
struct Rect {
    Vec2 position{0.0f};
    Vec2 size{0.0f};

    Vec2 min() const
    {
        return position;
    }

    Vec2 max() const
    {
        return position + size;
    }

    Vec2 center() const
    {
        return position + size * 0.5f;
    }

    // Левый и верхний края входят, правый и нижний - нет: точка на общем
    // крае двух соседей попадает ровно в одного.
    bool contains(const Vec2& point) const
    {
        return point.x >= position.x && point.y >= position.y && point.x < position.x + size.x
               && point.y < position.y + size.y;
    }

    bool operator==(const Rect&) const = default;
};

// Общая часть a и b; если они не пересекаются - пустой прямоугольник.
inline Rect intersection(const Rect& a, const Rect& b)
{
    const Vec2 min = glm::max(a.min(), b.min());
    const Vec2 max = glm::max(glm::min(a.max(), b.max()), min);

    return {min, max - min};
}

} // namespace yqlora
