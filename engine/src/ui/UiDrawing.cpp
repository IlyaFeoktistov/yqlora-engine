#include "yqlora/ui/UiDrawing.hpp"

#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiSystem.hpp"

namespace yqlora {

namespace {

void drawControl(const Control& control, const Mat3& parent, UiDrawList& list)
{
    const Mat3 transform = parent * control.localTransform();
    list.setTransform(transform);
    control.draw(list);
    if (control.clipChildren()) {
        list.pushClip(transformedBounds(transform, control.rect()));
    }
    forEachControlUnder(control, [&](Control& child) {
        drawControl(child, transform, list);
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
    for (const UiCanvas* canvas : system.canvases()) {
        if (!canvas->activeInHierarchy()) {
            continue;
        }
        Mat3 scale(1.0f);
        scale[0][0] = canvas->scaleFactor();
        scale[1][1] = canvas->scaleFactor();
        forEachControlUnder(*canvas, [&](Control& control) {
            drawControl(control, scale, list);
        });
    }
}

} // namespace yqlora
