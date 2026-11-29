#include "yqlora/editor/ui/gizmos/MotionGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/gameplay/Oscillator.hpp"
#include "yqlora/gameplay/PathMover.hpp"

#include <string>

namespace yqlora::editor {

namespace {

void drawPath(ImDrawList& list, const GizmoContext& context, const PathMover& mover, ImU32 color)
{
    const std::vector<Vec3> points = mover.pathPoints();
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (i > 0) {
            drawWorldLine(list, context, points[i - 1], points[i], color);
        }
        if (const auto screen = worldToScreen(context, points[i])) {
            drawHandle(list, *screen, color);
            list.AddText(*screen, color, std::to_string(i).c_str());
        }
    }
    if (mover.mode() == PathMode::Loop && points.size() > 2) {
        drawWorldLine(list, context, points.back(), points.front(), color);
    }
}

} // namespace

bool MotionGizmo::draw(GizmoContext& context)
{
    const Node* node = context.session.selectedNode();
    if (!node) {
        return false;
    }
    const ImU32 color = toImU32(context.theme.colors().motionGizmo);
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.PushClipRect(
        context.origin,
        ImVec2(context.origin.x + context.size.x, context.origin.y + context.size.y),
        true
    );
    for (const PathMover* mover : node->getComponents<PathMover>()) {
        drawPath(list, context, *mover, color);
    }
    for (const Oscillator* oscillator : node->getComponents<Oscillator>()) {
        const auto [low, high] = oscillator->swingEnds();
        drawWorldLine(list, context, low, high, color);
    }
    list.PopClipRect();

    return false;
}

} // namespace yqlora::editor
