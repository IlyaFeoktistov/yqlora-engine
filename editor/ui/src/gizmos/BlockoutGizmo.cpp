#include "yqlora/editor/ui/gizmos/BlockoutGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/editor/BlockoutEditing.hpp"
#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <vector>

namespace yqlora::editor {

namespace {

float snapStep(const GizmoContext& context)
{
    const SnapSettings& snap = context.settings.snap;

    return snap.grid || ImGui::GetIO().KeyCtrl ? snap.moveStep : 0.0f;
}

} // namespace

bool BlockoutGizmo::draw(GizmoContext& context)
{
    auto* node = dynamic_cast<Node3D*>(context.session.selectedNode());
    auto* shape = node ? node->getComponent<BlockoutShape>() : nullptr;
    const bool sameNode = node && ((m_face && m_face->node == node->id()) || (m_point && m_point->node == node->id()));
    if ((m_face || m_point) && !sameNode) {
        // Выделение или сцена сменились посреди перетаскивания.
        m_face.reset();
        m_point.reset();
    }
    if (!shape || context.camera.flying()) {
        return false;
    }

    return shape->kind() == BlockoutKind::Wall ? drawPoints(context, *node, *shape) : drawFaces(context, *node, *shape);
}

bool BlockoutGizmo::drawFaces(GizmoContext& context, Node3D& node, BlockoutShape& shape)
{
    if (m_face) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            continueFace(context, node, shape);
        } else {
            finishFace(context, node, shape);
        }
    }
    const auto handles = blockoutHandleShape(shape);
    if (!handles) {
        return m_face.has_value();
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const Mat4& world = node.worldMatrix();
    const EditorColors& colors = context.theme.colors();
    std::optional<ShapeHandle> hovered;
    float closest = kHandlePickPixels;
    for (const ShapeHandle& handle : shapeHandles()) {
        const auto screen = worldToScreen(context, Vec3(world * Vec4(handlePosition(*handles, handle), 1.0f)));
        if (!screen) {
            continue;
        }
        const float distance = mouseDistance(*screen);
        if (!m_face && context.mouseFree && distance <= closest) {
            hovered = handle;
            closest = distance;
        }
        const bool active = m_face ? m_face->handle == handle : hovered == handle;
        drawHandle(list, *screen, toImU32(active ? colors.selectionOutline : colors.colliderGizmo));
    }
    if (m_face && m_face->extrude && m_face->length >= kMinBlockoutSize) {
        // Будущая коробка - каркасом.
        Vec3 size = m_face->start.halfExtents * 2.0f;
        size[m_face->handle.axis] = m_face->length;
        const Vec3 middle = handlePosition(m_face->start, m_face->handle)
                            + handleDirection(m_face->start, m_face->handle) * (m_face->length * 0.5f);
        DebugLines lines;
        lines.box(middle, size * 0.5f, Quat(1.0f, 0.0f, 0.0f, 0.0f), DebugPen{});
        drawDebugLines(list, context, lines, world, toImU32(colors.selectionOutline));
    }
    if (!m_face && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const Vec3 along = Mat3(world) * handleDirection(*handles, *hovered);
        const float axisScale = glm::length(along);
        const Vec3 origin = Vec3(world * Vec4(handlePosition(*handles, *hovered), 1.0f));
        const auto start = axisScale > 0.0f ? closestOnLine(mouseRay(context), origin, along / axisScale)
                                            : std::nullopt;
        if (start) {
            m_face.emplace(
                FaceDrag{
                    .node = node.id(),
                    .handle = *hovered,
                    .start = *handles,
                    .lineOrigin = origin,
                    .lineDirection = along / axisScale,
                    .axisScale = axisScale,
                    .startAlong = *start,
                    .extrude = ImGui::GetIO().KeyShift,
                    .before = ComponentSnapshot(context.session.registry(), shape),
                    .nodeBefore = node.transform().values(),
                }
            );
        }
    }

    return m_face.has_value() || hovered.has_value();
}

void BlockoutGizmo::continueFace(GizmoContext& context, Node3D& node, BlockoutShape& shape)
{
    const auto along = closestOnLine(mouseRay(context), m_face->lineOrigin, m_face->lineDirection);
    if (!along) {
        return;
    }
    const float step = snapStep(context) / m_face->axisScale;
    const float distance = (*along - m_face->startAlong) / m_face->axisScale;
    if (m_face->extrude) {
        m_face->length = step > 0.0f ? std::round(distance / step) * step : distance;

        return;
    }
    // Пока тянут, фигура и узел меняются напрямую от начала; в историю -
    // один шаг в конце.
    m_face->before.restore(shape);
    node.transform().setValues(m_face->nodeBefore);
    const HandleDragOptions options{
        .symmetric = ImGui::GetIO().KeyAlt,
        .snapStep = step,
        .minHalfExtent = kMinBlockoutSize * 0.5f,
    };
    applyBlockoutHandleShape(shape, dragShapeHandle(m_face->start, m_face->handle, distance, options));
}

void BlockoutGizmo::finishFace(GizmoContext& context, Node3D& node, BlockoutShape& shape)
{
    FaceDrag drag = std::move(*m_face);
    m_face.reset();
    if (drag.extrude) {
        extrudeBlockout(context.session, shape, drag.handle, drag.length);
    } else {
        context.session.editing().commitComponentEdit(shape, drag.before, node, drag.nodeBefore);
    }
}

bool BlockoutGizmo::drawPoints(GizmoContext& context, Node3D& node, BlockoutShape& shape)
{
    const Mat4& world = node.worldMatrix();
    if (m_point) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            // Точка идёт по земле узла (его плоскость y = 0).
            const Vec3 up = glm::normalize(Mat3(world) * math::kWorldUp);
            if (const auto hit = rayPlane(mouseRay(context), Vec3(world[3]), up)) {
                Vec3 local = glm::inverse(world) * Vec4(*hit, 1.0f);
                const float step = snapStep(context);
                if (step > 0.0f) {
                    local = snapToGrid(local, step);
                }
                std::vector<Vec2> points = shape.points();
                if (m_point->point < points.size()) {
                    points[m_point->point] = {local.x, local.z};
                    shape.setPoints(points);
                }
            }
        } else {
            const ComponentSnapshot before = m_point->before;
            m_point.reset();
            context.session.editing().commitComponentEdit(shape, before);
        }
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    std::optional<std::size_t> hovered;
    float closest = kHandlePickPixels;
    const std::vector<Vec2>& points = shape.points();
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Vec3 at = Vec3(world * Vec4(points[i].x, 0.0f, points[i].y, 1.0f));
        const auto screen = worldToScreen(context, at);
        if (!screen) {
            continue;
        }
        const float distance = mouseDistance(*screen);
        if (!m_point && context.mouseFree && distance <= closest) {
            hovered = i;
            closest = distance;
        }
        const bool active = m_point ? m_point->point == i : hovered == i;
        drawHandle(list, *screen, toImU32(active ? colors.selectionOutline : colors.colliderGizmo));
    }
    if (!m_point && hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        m_point.emplace(
            PointDrag{
                .node = node.id(),
                .point = *hovered,
                .before = ComponentSnapshot(context.session.registry(), shape),
            }
        );
    }

    return m_point.has_value() || hovered.has_value();
}

} // namespace yqlora::editor
