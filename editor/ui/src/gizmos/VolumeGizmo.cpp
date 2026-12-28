#include "yqlora/editor/ui/gizmos/VolumeGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ShapeGizmoLines.hpp"
#include "yqlora/render/Decal.hpp"
#include "yqlora/render/FogVolume.hpp"
#include "yqlora/render/GiVolume.hpp"
#include "yqlora/render/PostProcessVolume.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <glm/gtc/matrix_transform.hpp>

namespace yqlora::editor {

bool VolumeGizmo::draw(GizmoContext& context)
{
    const auto* node = dynamic_cast<const Node3D*>(context.session.selectedNode());
    if (!node) {
        return false;
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImU32 color = toImU32(context.theme.colors().volumeGizmo);
    for (const auto& component : node->components()) {
        if (!component->enabled()) {
            continue;
        }
        if (const auto* post = dynamic_cast<const PostProcessVolume*>(component.get())) {
            drawDebugLines(list, context, zoneShapeLines(post->shape, worldScale(*node)), node->worldMatrix(), color);
        } else if (const auto* fog = dynamic_cast<const FogVolume*>(component.get())) {
            drawDebugLines(list, context, zoneShapeLines(fog->shape, worldScale(*node)), node->worldMatrix(), color);
        } else if (const auto* decal = dynamic_cast<const Decal*>(component.get())) {
            drawDebugLines(list, context, decalLines(decal->size), node->worldMatrix(), color);
        } else if (const auto* gi = dynamic_cast<const GiVolume*>(component.get())) {
            // Коробка GI - по осям мира, без поворота и масштаба узла.
            const Mat4 placed = glm::translate(Mat4(1.0f), node->worldPosition());
            drawDebugLines(list, context, boxLines(gi->size), placed, color);
        }
    }

    return false;
}

} // namespace yqlora::editor
