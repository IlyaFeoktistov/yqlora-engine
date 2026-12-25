#include "yqlora/editor/CanvasViewport.hpp"

#include "yqlora/render/FrameData.hpp"

#include <algorithm>

namespace yqlora::editor {

CanvasPlacement fittedPlacement(const Vec2& panel, const Vec2& screen)
{
    const Vec2 size = glm::max(screen, Vec2(1.0f));
    const float scale = std::min(panel.x / size.x, panel.y / size.y);

    return {(panel - size * scale) * math::kHalf, scale};
}

CanvasPlacement CanvasViewport::placement(const Vec2& panel, const Vec2& screen) const
{
    return m_free ? *m_free : fittedPlacement(panel, screen);
}

float CanvasViewport::zoom(const Vec2& panel, const Vec2& screen) const
{
    const float fitted = fittedPlacement(panel, screen).scale;

    return fitted > 0.0f ? placement(panel, screen).scale / fitted : 1.0f;
}

void CanvasViewport::zoomAt(const Vec2& point, float factor, const Vec2& panel, const Vec2& screen)
{
    const CanvasPlacement current = placement(panel, screen);
    const float fitted = fittedPlacement(panel, screen).scale;
    const float scale = std::clamp(current.scale * factor, fitted * kMinCanvasZoom, fitted * kMaxCanvasZoom);
    // Точка экрана под point остаётся под ним.
    const Vec2 screenPoint = (point - current.offset) / current.scale;
    m_free = CanvasPlacement{point - screenPoint * scale, scale};
}

void CanvasViewport::pan(const Vec2& delta, const Vec2& panel, const Vec2& screen)
{
    CanvasPlacement current = placement(panel, screen);
    current.offset += delta;
    m_free = current;
}

CanvasVisibleArea visibleArea(const CanvasPlacement& placement, const Vec2& panel, const Vec2& screen)
{
    const Vec2 min = glm::max(placement.offset, Vec2(0.0f));
    const Vec2 max = glm::min(placement.offset + screen * placement.scale, panel);

    return {min, glm::max(max - min, Vec2(0.0f))};
}

void placeUiFrame(UiFrameData& ui, const CanvasPlacement& placement, const CanvasVisibleArea& area)
{
    const Vec2 shift = placement.offset - area.origin;
    for (UiVertex& vertex : ui.vertices) {
        vertex.position = shift + vertex.position * placement.scale;
    }
    for (UiBatchData& batch : ui.batches) {
        if (batch.clip) {
            batch.clip = Rect{shift + batch.clip->position * placement.scale, batch.clip->size * placement.scale};
        }
    }
    ui.screenSize = area.size;
}

} // namespace yqlora::editor
