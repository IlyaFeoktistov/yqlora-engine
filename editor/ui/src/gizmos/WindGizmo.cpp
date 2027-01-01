#include "yqlora/editor/ui/gizmos/WindGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ShapeGizmoLines.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/wind/WindZone.hpp"

namespace yqlora::editor {

bool WindGizmo::draw(GizmoContext& context)
{
    const auto* node = dynamic_cast<const Node3D*>(context.session.selectedNode());
    if (!node) {
        return false;
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImU32 color = toImU32(context.theme.colors().windGizmo);
    for (const auto& component : node->components()) {
        const auto* zone = dynamic_cast<const WindZone*>(component.get());
        if (!zone || !zone->enabled()) {
            continue;
        }
        drawDebugLines(list, context, zoneShapeLines(zone->shape, worldScale(*node)), node->worldMatrix(), color);
        drawDebugLines(list, context, windArrowLines(zone->speed, zone->radial), unscaledWorld(*node), color);
    }

    return false;
}

} // namespace yqlora::editor
