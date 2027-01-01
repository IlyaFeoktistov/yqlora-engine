#include "yqlora/editor/ui/gizmos/AudioGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/editor/AudioGizmoLines.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ShapeGizmoLines.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora::editor {

bool AudioGizmo::draw(GizmoContext& context)
{
    const auto* node = dynamic_cast<const Node3D*>(context.session.selectedNode());
    if (!node) {
        return false;
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImU32 color = toImU32(context.theme.colors().audioGizmo);
    for (const auto& component : node->components()) {
        if (!component->enabled()) {
            continue;
        }
        if (const auto* source = dynamic_cast<const AudioSource*>(component.get())) {
            drawDebugLines(list, context, spatialSoundLines(source->spatialSound()), unscaledWorld(*node), color);
        } else if (const auto* reverb = dynamic_cast<const ReverbZone*>(component.get())) {
            drawDebugLines(list, context, zoneShapeLines(reverb->shape, worldScale(*node)), node->worldMatrix(), color);
        } else if (const auto* ambient = dynamic_cast<const AmbientZone*>(component.get())) {
            drawDebugLines(
                list,
                context,
                zoneShapeLines(ambient->shape, worldScale(*node)),
                node->worldMatrix(),
                color
            );
        } else if (const auto* probes = dynamic_cast<const AcousticProbes*>(component.get())) {
            drawDebugLines(list, context, boxLines(probes->size), node->worldMatrix(), color);
        }
    }

    return false;
}

} // namespace yqlora::editor
