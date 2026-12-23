#include "yqlora/ui/UiDrawing.hpp"

#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <vector>

namespace yqlora {

namespace {

struct Overlay {
    const Control* control;
    Mat3 transform;
};

void drawControl(const Control& control, const Mat3& parent, UiDrawList& list, std::vector<Overlay>& overlays)
{
    const Mat3 transform = parent * control.localTransform();
    list.setTransform(transform);
    control.draw(list);
    overlays.push_back({&control, transform});
    if (control.clipChildren()) {
        list.pushClip(transformedBounds(transform, control.rect()));
    }
    forEachControlUnder(control, [&](Control& child) {
        drawControl(child, transform, list, overlays);
    });
    if (control.clipChildren()) {
        list.popClip();
    }
    list.setTransform(transform);
    control.drawOverChildren(list);
}

} // namespace

void drawUi(const UiSystem& system, UiDrawList& list)
{
    std::vector<Overlay> overlays;
    for (const UiCanvas* canvas : system.canvases()) {
        if (!canvas->activeInHierarchy()) {
            continue;
        }
        Mat3 scale(1.0f);
        scale[0][0] = canvas->scaleFactor();
        scale[1][1] = canvas->scaleFactor();
        forEachControlUnder(*canvas, [&](Control& control) {
            drawControl(control, scale, list, overlays);
        });
    }
    // Всплывающие окна - поверх всех холстов, без обрезки.
    for (const Overlay& overlay : overlays) {
        list.setTransform(overlay.transform);
        overlay.control->drawOverlay(list);
    }
}

} // namespace yqlora
