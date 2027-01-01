#include "yqlora/editor/ui/gizmos/FoliageBrushGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/FoliageEditing.hpp"
#include "yqlora/editor/Picking.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace yqlora::editor {

namespace {

constexpr int kCircleSegments = 48;
// Во сколько раз [ и ] меняют радиус кисти.
constexpr float kRadiusStep = 1.25f;
// Круг чуть над поверхностью: иначе тест глубины линий срезал бы его.
constexpr float kCircleLift = 0.05f;

// Круг радиуса radius в плоскости поверхности под курсором.
void drawSurfaceCircle(ImDrawList& list, const GizmoContext& context, const SurfaceHit& hit, float radius, ImU32 color)
{
    const Vec3 normal = glm::normalize(hit.normal);
    const auto [tangent, bitangent] = foliageBrushAxes(normal);
    const Vec3 center = hit.point + normal * kCircleLift;
    const auto pointAt = [&](int segment) {
        const float angle = glm::two_pi<float>() * static_cast<float>(segment) / kCircleSegments;

        return center + (tangent * std::cos(angle) + bitangent * std::sin(angle)) * radius;
    };
    Vec3 previous = pointAt(0);
    for (int segment = 1; segment <= kCircleSegments; ++segment) {
        const Vec3 next = pointAt(segment);
        drawWorldLine(list, context, previous, next, color);
        previous = next;
    }
    // Черта по нормали: так встанут экземпляры с выравниванием по поверхности.
    drawWorldLine(list, context, center, center + normal * radius * math::kHalf, color);
}

} // namespace

bool FoliageBrushGizmo::draw(GizmoContext& context)
{
    FoliageEditing& editing = context.session.foliageEditing();
    if (!editing.active || !brushPanelShown(editing.panelFrame) || !editing.target()) {
        if (editing.stroking()) {
            editing.endStroke();
        }

        return false;
    }
    if (editing.stroking() && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        editing.endStroke();
    }
    if (context.camera.flying()) {
        return false;
    }
    if (context.mouseFree) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            editing.endStroke();
            editing.active = false;

            return true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) {
            editing.brush.radius = std::max(editing.brush.radius / kRadiusStep, kMinFoliageBrushRadius);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) {
            editing.brush.radius = std::min(editing.brush.radius * kRadiusStep, kMaxFoliageBrushRadius);
        }
    }
    const std::optional<SurfaceHit> hit = editing.surfaceUnder(mouseRay(context));
    if (!hit) {
        return editing.stroking();
    }
    if (context.mouseFree && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        editing.beginStroke(*hit);
    } else if (editing.stroking()) {
        editing.continueStroke(*hit);
    }
    drawSurfaceCircle(
        *ImGui::GetWindowDrawList(),
        context,
        *hit,
        editing.brush.radius,
        toImU32(context.theme.colors().foliageBrush)
    );

    // Курсор над поверхностью - щелчок для кисти, а не для выбора узла.
    return context.mouseFree || editing.stroking();
}

} // namespace yqlora::editor
