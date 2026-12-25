#include "yqlora/editor/ui/gizmos/AudioGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/editor/AudioGizmoLines.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <glm/geometric.hpp>

namespace yqlora::editor {

namespace {

// Мировая матрица узла без масштаба: сферы источника - в метрах, а не в
// масштабе узла.
Mat4 unscaled(const Node3D& node)
{
    const Mat4& world = node.worldMatrix();
    Mat4 result(1.0f);
    for (int axis = 0; axis < 3; ++axis) {
        const Vec3 column(world[axis]);
        const float length = glm::length(column);
        result[axis] = Vec4(length > 0.0f ? column / length : column, 0.0f);
    }
    result[3] = world[3];

    return result;
}

Vec3 scaleOf(const Node3D& node)
{
    const Mat4& world = node.worldMatrix();

    return {glm::length(Vec3(world[0])), glm::length(Vec3(world[1])), glm::length(Vec3(world[2]))};
}

} // namespace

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
            drawDebugLines(list, context, spatialSoundLines(source->spatialSound()), unscaled(*node), color);
        } else if (const auto* reverb = dynamic_cast<const ReverbZone*>(component.get())) {
            drawDebugLines(list, context, zoneShapeLines(reverb->shape, scaleOf(*node)), node->worldMatrix(), color);
        } else if (const auto* ambient = dynamic_cast<const AmbientZone*>(component.get())) {
            drawDebugLines(list, context, zoneShapeLines(ambient->shape, scaleOf(*node)), node->worldMatrix(), color);
        } else if (const auto* probes = dynamic_cast<const AcousticProbes*>(component.get())) {
            drawDebugLines(list, context, probeBoxLines(probes->size), node->worldMatrix(), color);
        }
    }

    return false;
}

} // namespace yqlora::editor
