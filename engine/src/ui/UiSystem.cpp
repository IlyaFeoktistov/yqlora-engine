#include "yqlora/ui/UiSystem.hpp"

#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiCanvas.hpp"

#include <algorithm>

namespace yqlora {

void UiSystem::lateUpdate(float /*deltaSeconds*/)
{
    layout();
}

void UiSystem::updateTransforms()
{
    layout();
}

void UiSystem::onBranchChanged(Node& /*node*/)
{
    // Включённый или выключенный узел, перенос к другому родителю: место
    // элементов могло измениться. Без холстов раскладывать нечего.
    if (!m_canvases.empty()) {
        invalidate();
    }
}

void UiSystem::setScreenSize(const Vec2& size)
{
    if (size != m_screenSize) {
        m_screenSize = size;
        invalidate();
    }
}

void UiSystem::layout()
{
    if (!m_dirty) {
        return;
    }
    m_dirty = false;
    for (UiCanvas* canvas : m_canvases) {
        if (canvas->activeInHierarchy()) {
            layoutCanvas(*canvas);
        }
    }
}

void UiSystem::layoutCanvas(UiCanvas& canvas)
{
    const float scale = canvasScaleFactor(canvas, m_screenSize);
    // Свёрнутое окно: экрана нет, раскладка остаётся прежней.
    if (scale <= 0.0f) {
        return;
    }
    canvas.m_scaleFactor = scale;
    canvas.m_size = m_screenSize / scale;
    const Rect whole{Vec2(0.0f), canvas.m_size};
    forEachControlUnder(canvas, [](Control& control) {
        control.updateMinimumSize();
    });
    forEachControlUnder(canvas, [&](Control& control) {
        Control::arrange(control, anchoredRect(control, whole));
    });
}

void UiSystem::add(UiCanvas& canvas)
{
    if (std::ranges::find(m_canvases, &canvas) == m_canvases.end()) {
        m_canvases.push_back(&canvas);
        sortCanvases();
    }
    invalidate();
}

void UiSystem::remove(const UiCanvas& canvas)
{
    std::erase(m_canvases, &canvas);
    invalidate();
}

void UiSystem::sortCanvases()
{
    std::ranges::stable_sort(m_canvases, {}, &UiCanvas::order);
}

} // namespace yqlora
