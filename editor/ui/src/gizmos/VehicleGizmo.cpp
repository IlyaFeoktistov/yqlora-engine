#include "yqlora/editor/ui/gizmos/VehicleGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <glm/gtc/constants.hpp>
#include <imgui.h>

#include <cmath>
#include <vector>

namespace yqlora::editor {

namespace {

constexpr int kRimSegments = 32;
// Засечки на концах хода подвески, м.
constexpr float kTickHalfLength = 0.08f;
constexpr float kFaintAlpha = 0.6f;

// Машина выбранного узла: на нём самом или, если это колесо, выше него.
Vehicle* vehicleOf(Node* node)
{
    if (!node) {
        return nullptr;
    }
    const std::vector<Vehicle*> own = node->getComponents<Vehicle>();
    if (!own.empty()) {
        return own.front();
    }
    if (node->getComponents<VehicleWheel>().empty()) {
        return nullptr;
    }
    for (Node* parent = node->parent(); parent; parent = parent->parent()) {
        const std::vector<Vehicle*> above = parent->getComponents<Vehicle>();
        if (!above.empty()) {
            return above.front();
        }
    }

    return nullptr;
}

void drawWheel(
    DebugLines& rims,
    DebugLines& travel,
    const VehicleWheel& wheel,
    const Quat& vehicleRotation,
    const DebugPen& pen
)
{
    const auto* node = dynamic_cast<const Node3D*>(wheel.owner());
    if (!node) {
        return;
    }
    const Vec3 center = node->worldPosition();
    const Vec3 up = vehicleRotation * Vec3(0.0f, 1.0f, 0.0f);
    const Vec3 forward = vehicleRotation * Vec3(0.0f, 0.0f, -1.0f);
    const Vec3 side = vehicleRotation * Vec3(1.0f, 0.0f, 0.0f);
    const float radius = wheel.radius();
    const float halfWidth = wheel.width() * 0.5f;
    // Две кромки шины: ширина колеса видна сразу.
    for (const float offset : {-halfWidth, halfWidth}) {
        Vec3 previous = center + side * offset + up * radius;
        for (int segment = 1; segment <= kRimSegments; ++segment) {
            const float angle = glm::two_pi<float>() * static_cast<float>(segment) / kRimSegments;
            const Vec3 next = center + side * offset + (up * std::cos(angle) + forward * std::sin(angle)) * radius;
            rims.line(previous, next, pen);
            previous = next;
        }
    }
    const float half = wheel.suspensionTravel() * 0.5f;
    const Vec3 top = center + up * half;
    const Vec3 bottom = center - up * half;
    travel.line(top, bottom, pen);
    travel.line(top - forward * kTickHalfLength, top + forward * kTickHalfLength, pen);
    travel.line(bottom - forward * kTickHalfLength, bottom + forward * kTickHalfLength, pen);
}

} // namespace

bool VehicleGizmo::draw(GizmoContext& context)
{
    const Vehicle* vehicle = vehicleOf(context.session.selectedNode());
    const auto* vehicleNode = vehicle ? dynamic_cast<const Node3D*>(vehicle->owner()) : nullptr;
    if (!vehicleNode) {
        return false;
    }
    const Vec4& color = context.theme.colors().vehicleGizmo;
    const Quat rotation = poseOf(vehicleNode->worldMatrix()).rotation;
    const DebugPen pen{.color = color};
    DebugLines rims;
    DebugLines travel;
    for (const VehicleWheel* wheel : vehicle->wheels()) {
        drawWheel(rims, travel, *wheel, rotation, pen);
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    drawDebugLines(list, context, rims, Mat4(1.0f), toImU32(color));
    drawDebugLines(list, context, travel, Mat4(1.0f), toImU32(color, kFaintAlpha));

    return false;
}

} // namespace yqlora::editor
