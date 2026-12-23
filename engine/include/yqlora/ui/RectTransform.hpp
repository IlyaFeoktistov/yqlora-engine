#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>

namespace yqlora {

// Как элемент занимает место, которое ему дал контейнер, по одной оси.
// Fill - всё место; остальные - свой минимальный размер у начала, в
// середине или у конца места.
enum class SizeFit : std::uint8_t {
    Fill,
    Start,
    Center,
    End,
};

// Сторона нового элемента по умолчанию, в единицах холста.
inline constexpr float kDefaultControlSize = 100.0f;

// Прямоугольник элемента Control относительно прямоугольника родителя.
// Встроенный компонент: создаётся вместе с Control, снять его нельзя.
//
// Якоря - доли прямоугольника родителя (0 - левый или верхний край, 1 -
// правый или нижний), отступы - единицы холста от якорей: левый верхний
// угол элемента = родитель + anchorMin * размер родителя + offsetMin,
// правый нижний - то же с anchorMax и offsetMax. Равные якоря держат
// размер, разные - растягивают элемент вместе с родителем.
//
// Элемент в контейнере ставит контейнер: якоря и отступы не действуют,
// действуют флаги размера (fit, expand, stretchRatio).
class YQLORA_API RectTransform final : public Component {
public:
    YQLORA_TYPE(RectTransform, Component)

    const Vec2& anchorMin() const
    {
        return m_anchorMin;
    }

    const Vec2& anchorMax() const
    {
        return m_anchorMax;
    }

    const Vec2& offsetMin() const
    {
        return m_offsetMin;
    }

    const Vec2& offsetMax() const
    {
        return m_offsetMax;
    }

    void setAnchorMin(const Vec2& anchor);
    void setAnchorMax(const Vec2& anchor);
    void setOffsetMin(const Vec2& offset);
    void setOffsetMax(const Vec2& offset);

    // Точка элемента (доли его размера), вокруг которой он поворачивается и
    // масштабируется и которая остаётся на месте, когда элемент растёт до
    // минимального размера.
    const Vec2& pivot() const
    {
        return m_pivot;
    }

    void setPivot(const Vec2& pivot);

    // Поворот в градусах по часовой стрелке и масштаб вокруг pivot. На
    // раскладку не влияют: меняют только то, как элемент выглядит.
    float rotationDegrees() const
    {
        return m_rotationDegrees;
    }

    void setRotationDegrees(float degrees);

    const Vec2& scale() const
    {
        return m_scale;
    }

    void setScale(const Vec2& scale);

    // Меньше этого элемент не бывает, даже если якоря или контейнер дают
    // меньше. Содержимое (дети контейнера, текст) может требовать больше.
    const Vec2& minSize() const
    {
        return m_minSize;
    }

    void setMinSize(const Vec2& size);

    SizeFit horizontalFit() const
    {
        return m_horizontalFit;
    }

    SizeFit verticalFit() const
    {
        return m_verticalFit;
    }

    void setHorizontalFit(SizeFit fit);
    void setVerticalFit(SizeFit fit);

    // Элемент забирает свободное место контейнера по оси (вместе с другими
    // такими же, по их stretchRatio).
    bool horizontalExpand() const
    {
        return m_horizontalExpand;
    }

    bool verticalExpand() const
    {
        return m_verticalExpand;
    }

    void setHorizontalExpand(bool expand);
    void setVerticalExpand(bool expand);

    // Доля свободного места среди растягивающихся соседей: 2 - вдвое больше,
    // чем у соседа с 1.
    float stretchRatio() const
    {
        return m_stretchRatio;
    }

    void setStretchRatio(float ratio);

private:
    friend class Control;
    RectTransform() = default;

    // Значения изменились: раскладка холста устарела.
    void touch();

    Vec2 m_anchorMin{0.0f};
    Vec2 m_anchorMax{0.0f};
    Vec2 m_offsetMin{0.0f};
    Vec2 m_offsetMax{kDefaultControlSize};
    Vec2 m_pivot{0.5f};
    float m_rotationDegrees = 0.0f;
    Vec2 m_scale{1.0f};
    Vec2 m_minSize{0.0f};
    SizeFit m_horizontalFit = SizeFit::Fill;
    SizeFit m_verticalFit = SizeFit::Fill;
    bool m_horizontalExpand = false;
    bool m_verticalExpand = false;
    float m_stretchRatio = 1.0f;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::SizeFit, "Fill", "Start", "Center", "End")
