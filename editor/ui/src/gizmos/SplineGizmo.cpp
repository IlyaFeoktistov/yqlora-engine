#include "yqlora/editor/ui/gizmos/SplineGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/editor/SplineEditing.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/splines/Spline.hpp"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <limits>
#include <vector>

namespace yqlora::editor {

namespace {

// Ручка касательной стоит на трети касательной: так кривая Эрмита
// совпадает с Безье, у которой это контрольная точка.
constexpr float kTangentHandleShare = 1.0f / 3.0f;
// Отрезков линии кривой на метр и предел: кривая видна гладкой.
constexpr float kCurveStepsPerMeter = 4.0f;
constexpr int kMaxCurveSteps = 2048;

Vec3 toWorld(const Mat4& world, const Vec3& local)
{
    return Vec3(world * Vec4(local, 1.0f));
}

// Точка кривой, ближе всех к лучу ray (по отсчётам вдоль длины).
Vec3 rayClosestPoint(const Ray& ray, const Spline& spline)
{
    const float length = spline.length();
    const int steps = std::clamp(static_cast<int>(length * kCurveStepsPerMeter), 1, kMaxCurveSteps);
    const Vec3 direction = glm::normalize(ray.direction);
    Vec3 best = spline.pointAt(0.0f);
    float bestSquared = std::numeric_limits<float>::max();
    for (int i = 0; i <= steps; ++i) {
        const Vec3 point = spline.pointAt(length * static_cast<float>(i) / static_cast<float>(steps));
        const Vec3 offset = point - ray.origin;
        const Vec3 across = offset - direction * glm::dot(offset, direction);
        const float squared = glm::dot(across, across);
        if (squared < bestSquared) {
            bestSquared = squared;
            best = point;
        }
    }

    return best;
}

} // namespace

bool SplineGizmo::draw(GizmoContext& context)
{
    auto* node = dynamic_cast<Node3D*>(context.session.selectedNode());
    auto* spline = node ? node->getComponent<Spline>() : nullptr;
    if (!node || node->id() != m_selectedNode) {
        m_selected.reset();
        m_selectedNode = node ? node->id() : 0;
    }
    if (m_drag && (!node || m_drag->node != node->id())) {
        // Выделение или сцена сменились посреди перетаскивания.
        m_drag.reset();
    }
    if (!spline || context.camera.flying()) {
        return false;
    }
    if (m_drag) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            continueDrag(context, *node, *spline);
        } else {
            const ComponentSnapshot before = m_drag->before;
            m_drag.reset();
            context.session.editing().commitComponentEdit(*spline, before);
        }
    }

    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const ImU32 lineColor = toImU32(colors.volumeGizmo);
    const float length = spline->length();
    if (length > 0.0f) {
        const int steps = std::clamp(static_cast<int>(length * kCurveStepsPerMeter), 1, kMaxCurveSteps);
        Vec3 previous = spline->pointAt(0.0f);
        for (int i = 1; i <= steps; ++i) {
            const Vec3 next = spline->pointAt(length * static_cast<float>(i) / static_cast<float>(steps));
            drawWorldLine(list, context, previous, next, lineColor);
            previous = next;
        }
    }

    const Mat4& world = node->worldMatrix();
    const std::vector<SplinePoint>& points = spline->points();
    std::optional<Handle> hovered;
    float closest = kHandlePickPixels;
    const auto consider = [&](const Handle& handle, const Vec3& at, ImU32 color) {
        const auto screen = worldToScreen(context, at);
        if (!screen) {
            return;
        }
        const float distance = mouseDistance(*screen);
        if (!m_drag && context.mouseFree && distance <= closest) {
            hovered = handle;
            closest = distance;
        }
        const bool active = m_drag
                                ? m_drag->handle == handle
                                : hovered == handle || (handle.kind == HandleKind::Point && m_selected == handle.point);
        drawHandle(list, *screen, active ? toImU32(colors.selectionOutline) : color);
    };
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Vec3 at = toWorld(world, points[i].position);
        if (points[i].tangent == SplineTangent::Free) {
            const Vec3 out = toWorld(world, points[i].position + spline->outTangentOf(i) * kTangentHandleShare);
            const Vec3 in = toWorld(world, points[i].position - spline->inTangentOf(i) * kTangentHandleShare);
            drawWorldLine(list, context, in, out, lineColor);
            consider({i, HandleKind::OutTangent}, out, lineColor);
            consider({i, HandleKind::InTangent}, in, lineColor);
        }
        consider({i, HandleKind::Point}, at, toImU32(colors.colliderGizmo));
    }

    const bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    if (!m_drag && hovered && click) {
        m_drag.emplace(
            Drag{
                .node = node->id(),
                .handle = *hovered,
                .before = ComponentSnapshot(context.session.registry(), *spline),
            }
        );
        if (hovered->kind == HandleKind::Point) {
            m_selected = hovered->point;
        }
    }
    // Ctrl и щелчок у кривой: новая точка там, форма та же.
    if (!m_drag && !hovered && click && ImGui::GetIO().KeyCtrl && context.mouseFree && length > 0.0f) {
        const Ray ray = mouseRay(context);
        const float along = spline->nearestDistance(rayClosestPoint(ray, *spline));
        const auto screen = worldToScreen(context, spline->pointAt(along));
        if (screen && mouseDistance(*screen) <= kHandlePickPixels) {
            const ComponentSnapshot before(context.session.registry(), *spline);
            m_selected = insertPointOnCurve(*spline, along);
            context.session.editing().commitComponentEdit(*spline, before);

            return true;
        }
    }
    if (!m_drag && m_selected && *m_selected < points.size() && ImGui::IsWindowFocused()
        && ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        const ComponentSnapshot before(context.session.registry(), *spline);
        spline->removePoint(*m_selected);
        context.session.editing().commitComponentEdit(*spline, before);
        m_selected.reset();

        return true;
    }

    return m_drag.has_value() || hovered.has_value();
}

void SplineGizmo::continueDrag(GizmoContext& context, Node3D& node, Spline& spline)
{
    const Mat4& world = node.worldMatrix();
    const Mat4 toLocal = glm::inverse(world);
    const std::size_t index = m_drag->handle.point;
    if (index >= spline.points().size()) {
        return;
    }
    const Ray ray = mouseRay(context);
    const Vec3 point = toWorld(world, spline.points()[index].position);
    if (m_drag->handle.kind == HandleKind::Point) {
        // По поверхности под курсором (привязка к земле), иначе - по
        // горизонтали на высоте точки.
        std::optional<Vec3> target;
        if (const auto hit = raycastSurfaces(node.scene() ? *node.scene() : context.session.scene(), ray, &node)) {
            target = hit->point;
        } else {
            target = rayPlane(ray, point, math::kWorldUp);
        }
        if (!target) {
            return;
        }
        Vec3 local = Vec3(toLocal * Vec4(*target, 1.0f));
        if (const float step = snapStep(context); step > 0.0f) {
            local = snapToGrid(local, step);
        }
        std::vector<SplinePoint> points = spline.points();
        points[index].position = local;
        spline.setPoints(std::move(points));

        return;
    }
    // Ручка касательной - в плоскости, повёрнутой к камере, через точку.
    const Vec3 facing = glm::normalize(context.view.position - point);
    const auto target = rayPlane(ray, point, facing);
    if (!target) {
        return;
    }
    const Vec3 offset = Vec3(toLocal * Vec4(*target, 1.0f)) - spline.points()[index].position;
    const bool out = m_drag->handle.kind == HandleKind::OutTangent;
    const Vec3 tangent = (out ? offset : -offset) / kTangentHandleShare;
    const bool separate = ImGui::GetIO().KeyAlt;
    if (out) {
        setPointTangent(spline, index, tangent, separate);
    } else {
        // Вход тянут за свою ручку: выход повторяет его, если не Alt.
        const Vec3 keptOut = spline.outTangentOf(index);
        setPointTangent(spline, index, separate ? keptOut : tangent, true);
        std::vector<SplinePoint> points = spline.points();
        points[index].inTangent = tangent;
        spline.setPoints(std::move(points));
    }
}

} // namespace yqlora::editor
