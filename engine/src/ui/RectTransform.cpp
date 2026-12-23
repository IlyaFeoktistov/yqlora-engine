#include "yqlora/ui/RectTransform.hpp"

#include "yqlora/ui/Control.hpp"

#include <algorithm>

namespace yqlora {

void RectTransform::setAnchorMin(const Vec2& anchor)
{
    m_anchorMin = anchor;
    touch();
}

void RectTransform::setAnchorMax(const Vec2& anchor)
{
    m_anchorMax = anchor;
    touch();
}

void RectTransform::setOffsetMin(const Vec2& offset)
{
    m_offsetMin = offset;
    touch();
}

void RectTransform::setOffsetMax(const Vec2& offset)
{
    m_offsetMax = offset;
    touch();
}

void RectTransform::setPivot(const Vec2& pivot)
{
    m_pivot = pivot;
    touch();
}

void RectTransform::setRotationDegrees(float degrees)
{
    m_rotationDegrees = degrees;
    touch();
}

void RectTransform::setScale(const Vec2& scale)
{
    m_scale = scale;
    touch();
}

void RectTransform::setMinSize(const Vec2& size)
{
    m_minSize = glm::max(size, Vec2(0.0f));
    touch();
}

void RectTransform::setHorizontalFit(SizeFit fit)
{
    m_horizontalFit = fit;
    touch();
}

void RectTransform::setVerticalFit(SizeFit fit)
{
    m_verticalFit = fit;
    touch();
}

void RectTransform::setHorizontalExpand(bool expand)
{
    m_horizontalExpand = expand;
    touch();
}

void RectTransform::setVerticalExpand(bool expand)
{
    m_verticalExpand = expand;
    touch();
}

void RectTransform::setStretchRatio(float ratio)
{
    m_stretchRatio = std::max(ratio, 0.0f);
    touch();
}

void RectTransform::touch()
{
    // Встроенный компонент живёт только на Control; до подключения узла нет.
    if (Node* node = owner()) {
        static_cast<Control*>(node)->invalidateLayout();
    }
}

} // namespace yqlora
