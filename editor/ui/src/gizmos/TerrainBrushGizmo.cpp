#include "yqlora/editor/ui/gizmos/TerrainBrushGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/TerrainEditing.hpp"
#include "yqlora/terrain/Terrain.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace yqlora::editor {

namespace {

constexpr int kCircleSegments = 48;
// Во сколько раз [ и ] меняют радиус кисти.
constexpr float kRadiusStep = 1.25f;
// Круг чуть над землёй: иначе тест глубины линий отрезал бы его на склонах.
constexpr float kCircleLift = 0.05f;

// Круг радиуса radius вокруг center по земле ландшафта.
void drawGroundCircle(
    ImDrawList& list,
    const GizmoContext& context,
    const Terrain& terrain,
    const Vec3& center,
    float radius,
    ImU32 color
)
{
    const auto pointAt = [&](int segment) {
        const float angle = 2.0f * glm::pi<float>() * static_cast<float>(segment) / kCircleSegments;
        Vec3 point = center + Vec3(std::cos(angle), 0.0f, std::sin(angle)) * radius;
        point.y = terrain.heightAt(point.x, point.z).value_or(center.y) + kCircleLift;

        return point;
    };
    Vec3 previous = pointAt(0);
    for (int segment = 1; segment <= kCircleSegments; ++segment) {
        const Vec3 next = pointAt(segment);
        drawWorldLine(list, context, previous, next, color);
        previous = next;
    }
}

// Квадрат штампа со стороной 2 * radius, повёрнутый на degrees, по земле.
void drawGroundSquare(
    ImDrawList& list,
    const GizmoContext& context,
    const Terrain& terrain,
    const Vec3& center,
    float radius,
    float degrees,
    ImU32 color
)
{
    constexpr int kSideSegments = kCircleSegments / 4;
    const float angle = glm::radians(degrees);
    const Vec2 axisX(std::cos(angle), std::sin(angle));
    const Vec2 axisZ(-axisX.y, axisX.x);
    const Vec2 corners[] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}, {-1.0f, -1.0f}};
    const auto pointAt = [&](const Vec2& share) {
        const Vec2 offset = (axisX * share.x + axisZ * share.y) * radius;
        Vec3 point = center + Vec3(offset.x, 0.0f, offset.y);
        point.y = terrain.heightAt(point.x, point.z).value_or(center.y) + kCircleLift;

        return point;
    };
    for (int side = 0; side < 4; ++side) {
        Vec3 previous = pointAt(corners[side]);
        for (int segment = 1; segment <= kSideSegments; ++segment) {
            const float t = static_cast<float>(segment) / kSideSegments;
            const Vec3 next = pointAt(glm::mix(corners[side], corners[side + 1], t));
            drawWorldLine(list, context, previous, next, color);
            previous = next;
        }
    }
}

} // namespace

bool TerrainBrushGizmo::draw(GizmoContext& context)
{
    TerrainEditing& editing = context.session.terrainEditing();
    const Terrain* terrain = editing.active && brushPanelShown(editing.panelFrame) ? editing.target() : nullptr;
    if (!terrain) {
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
            editing.brush.radius = std::max(editing.brush.radius / kRadiusStep, kMinTerrainBrushRadius);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) {
            editing.brush.radius = std::min(editing.brush.radius * kRadiusStep, kMaxTerrainBrushRadius);
        }
    }
    const std::optional<Vec3> point = editing.pointUnder(mouseRay(context));
    if (!point) {
        return editing.stroking();
    }
    if (context.mouseFree && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        editing.beginStroke(*point);
    } else if (editing.stroking()) {
        editing.continueStroke(*point, ImGui::GetIO().DeltaTime);
    }

    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImU32 color = toImU32(context.theme.colors().terrainBrush);
    const TerrainBrush& brush = editing.brush;
    if (editing.stampTexture != 0) {
        drawGroundSquare(list, context, *terrain, *point, brush.radius, brush.stampRotation, color);

        return context.mouseFree || editing.stroking();
    }
    drawGroundCircle(list, context, *terrain, *point, brush.radius, color);
    const float inner = brush.radius * (1.0f - std::clamp(brush.falloff, 0.0f, 1.0f));
    if (inner > 0.0f && inner < brush.radius) {
        drawGroundCircle(list, context, *terrain, *point, inner, toImU32(context.theme.colors().terrainBrush, 0.5f));
    }

    // Курсор над землёй - щелчок для кисти, а не для выбора узла.
    return context.mouseFree || editing.stroking();
}

} // namespace yqlora::editor
