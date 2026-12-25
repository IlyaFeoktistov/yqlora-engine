#include "yqlora/editor/ui/gizmos/InteractionGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/gameplay/Interactor.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <utility>

namespace yqlora::editor {

namespace {

// Отрезков на дугу конуса: глазу хватает, чтобы дуга не была ломаной.
constexpr int kArcSegments = 16;

void drawCone(
    ImDrawList& list,
    const GizmoContext& context,
    const Node3D& node,
    const Interactor& interactor,
    ImU32 color
)
{
    const Vec3 origin = node.worldPosition();
    const Vec3 forward = node.worldForward();
    const float angle = glm::radians(interactor.coneAngle());
    // Дуга в плоскости земли: так поиск видно сверху, где его и настраивают.
    const auto edge = [&](float turn) {
        return origin + glm::angleAxis(turn, math::kWorldUp) * forward * interactor.distance();
    };
    drawWorldLine(list, context, origin, edge(angle), color);
    drawWorldLine(list, context, origin, edge(-angle), color);
    for (int i = 0; i < kArcSegments; ++i) {
        const float from = -angle + 2.0f * angle * static_cast<float>(i) / kArcSegments;
        const float to = -angle + 2.0f * angle * static_cast<float>(i + 1) / kArcSegments;
        drawWorldLine(list, context, edge(from), edge(to), color);
    }
}

// Сфера Ahead - тремя окружностями по осям мира.
void drawSphere(ImDrawList& list, const GizmoContext& context, const Interactor::Sphere& sphere, ImU32 color)
{
    const Vec3 right = glm::cross(math::kWorldForward, math::kWorldUp);
    // Ось окружности и радиус-вектор, перпендикулярный ей.
    const std::pair<Vec3, Vec3> circles[] = {
        {math::kWorldUp, math::kWorldForward},
        {math::kWorldForward, math::kWorldUp},
        {right, math::kWorldUp},
    };
    for (const auto& [axis, side] : circles) {
        const auto point = [&](int i) {
            const float turn = glm::two_pi<float>() * static_cast<float>(i) / (kArcSegments * 2);
            return sphere.center + glm::angleAxis(turn, axis) * side * sphere.radius;
        };
        for (int i = 0; i < kArcSegments * 2; ++i) {
            drawWorldLine(list, context, point(i), point(i + 1), color);
        }
    }
}

} // namespace

bool InteractionGizmo::draw(GizmoContext& context)
{
    const auto* node = dynamic_cast<const Node3D*>(context.session.selectedNode());
    if (!node) {
        return false;
    }
    const ImU32 color = toImU32(context.theme.colors().interactionGizmo);
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.PushClipRect(
        context.origin,
        ImVec2(context.origin.x + context.size.x, context.origin.y + context.size.y),
        true
    );
    for (const Interactor* interactor : node->getComponents<Interactor>()) {
        if (interactor->mode() == InteractMode::Nearby) {
            drawCone(list, context, *node, *interactor, color);
        } else if (interactor->mode() == InteractMode::Ahead) {
            if (const auto sphere = interactor->aheadSphere()) {
                drawSphere(list, context, *sphere, color);
            }
        } else if (const auto ray = interactor->lookRay()) {
            const Vec3 end = ray->origin + glm::normalize(ray->direction) * interactor->distance();
            drawWorldLine(list, context, ray->origin, end, color);
        }
    }
    list.PopClipRect();

    return false;
}

} // namespace yqlora::editor
