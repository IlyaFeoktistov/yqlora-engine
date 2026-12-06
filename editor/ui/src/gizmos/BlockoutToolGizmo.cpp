#include "yqlora/editor/ui/gizmos/BlockoutToolGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/editor/BlockoutEditing.hpp"
#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/EditorSettings.hpp"
#include "yqlora/editor/Picking.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <optional>

namespace yqlora::editor {

namespace {

// Та же панель, что у манипуляторов, строкой ниже.
constexpr float kToolbarMargin = 8.0f;
constexpr float kButtonSpacing = 2.0f;

struct SurfacePoint {
    Vec3 point{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Поверхность под курсором, а мимо мешей - земля (y = 0).
std::optional<SurfacePoint> surfaceUnderMouse(const GizmoContext& context)
{
    const Ray ray = mouseRay(context);
    if (const auto hit = raycastSurfaces(context.session.scene(), ray)) {
        return SurfacePoint{hit->point, hit->normal};
    }
    if (const auto ground = rayPlane(ray, Vec3(0.0f), math::kWorldUp)) {
        return SurfacePoint{*ground, math::kWorldUp};
    }

    return std::nullopt;
}

float gridStep(const GizmoContext& context)
{
    const SnapSettings& snap = context.settings.snap;

    return snap.grid || ImGui::GetIO().KeyCtrl ? snap.moveStep : 0.0f;
}

} // namespace

bool BlockoutToolGizmo::draw(GizmoContext& context)
{
    const bool overToolbar = drawToolbar(context);
    if (m_mode == Mode::Off || context.camera.flying() || overToolbar) {
        return overToolbar;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) && context.mouseFree) {
        if (m_phase == Phase::Idle && m_points.empty()) {
            m_mode = Mode::Off;
        }
        cancel();

        return true;
    }

    return m_mode == Mode::Block ? drawBlock(context) : drawWall(context);
}

bool BlockoutToolGizmo::drawToolbar(const GizmoContext& context)
{
    struct Button {
        Mode mode;
        const char* icon;
        const char* labelKey;
    };
    static constexpr Button kButtons[] = {
        {Mode::Block, icons::kBlockoutBlockTool, "editor.tool.blockoutBlock"},
        {Mode::Wall, icons::kBlockoutWallTool, "editor.tool.blockoutWall"},
    };
    const float top = context.origin.y + kToolbarMargin + ImGui::GetFrameHeightWithSpacing();
    ImGui::SetCursorScreenPos(ImVec2(context.origin.x + kToolbarMargin, top));
    bool hovered = false;
    for (const Button& button : kButtons) {
        if (iconButton(button.icon, m_mode == button.mode)) {
            m_mode = m_mode == button.mode ? Mode::Off : button.mode;
            cancel();
        }
        hovered = hovered || ImGui::IsItemHovered();
        ImGui::SetItemTooltip("%s", tr(button.labelKey).c_str());
        ImGui::SameLine(0.0f, kButtonSpacing);
    }
    ImGui::NewLine();

    return hovered;
}

bool BlockoutToolGizmo::drawBlock(GizmoContext& context)
{
    const float step = gridStep(context);
    const Ray ray = mouseRay(context);
    switch (m_phase) {
    case Phase::Idle:
        if (context.mouseFree && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (const auto surface = surfaceUnderMouse(context)) {
                m_from = surface->point;
                m_to = surface->point;
                m_normal = surface->normal;
                m_height = 0.0f;
                m_phase = Phase::Base;
            }
        }
        break;
    case Phase::Base:
        if (const auto point = rayPlane(ray, m_from, m_normal)) {
            m_to = *point;
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            m_phase = Phase::Height;
        }
        break;
    case Phase::Height: {
        const BlockDraft base = blockDraft(m_from, m_to, m_normal, 0.0f, step);
        if (const auto along = closestOnLine(ray, base.position, m_normal)) {
            m_height = *along;
        }
        if (context.mouseFree && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            createBlock(
                context.session,
                blockDraft(m_from, m_to, m_normal, m_height, step),
                context.session.blockoutMaterial()
            );
            cancel();

            return true;
        }
        break;
    }
    }
    if (m_phase != Phase::Idle) {
        const BlockDraft draft = blockDraft(m_from, m_to, m_normal, m_height, step);
        DebugLines lines;
        lines.box(Vec3(0.0f, draft.size.y * 0.5f, 0.0f), draft.size * 0.5f, Quat(1.0f, 0.0f, 0.0f, 0.0f), DebugPen{});
        const Mat4 transform = glm::translate(Mat4(1.0f), draft.position) * glm::mat4_cast(draft.rotation);
        drawDebugLines(
            *ImGui::GetWindowDrawList(),
            context,
            lines,
            transform,
            toImU32(context.theme.colors().selectionOutline)
        );
    }

    return context.mouseFree;
}

bool BlockoutToolGizmo::drawWall(GizmoContext& context)
{
    const float step = gridStep(context);
    std::optional<Vec3> cursor;
    if (const auto surface = surfaceUnderMouse(context)) {
        cursor = step > 0.0f ? snapToGrid(surface->point, step) : surface->point;
    }
    const auto finish = [&](bool closed) {
        createWall(
            context.session,
            m_points,
            closed,
            kDefaultWallHeight,
            kDefaultBlockoutThickness,
            context.session.blockoutMaterial()
        );
        cancel();
    };
    if (context.mouseFree && cursor) {
        const auto first = m_points.empty() ? std::nullopt : worldToScreen(context, m_points.front());
        const bool onFirst = first && m_points.size() > 2 && mouseDistance(*first) <= kHandlePickPixels;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && m_points.size() >= 2) {
            finish(false);
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (onFirst) {
                finish(true);
            } else {
                m_points.push_back(*cursor);
            }
        }
    }
    if ((ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) && m_points.size() >= 2) {
        finish(false);
    }

    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImU32 color = toImU32(context.theme.colors().selectionOutline);
    for (std::size_t i = 0; i < m_points.size(); ++i) {
        if (i > 0) {
            drawWorldLine(list, context, m_points[i - 1], m_points[i], color);
        }
        if (const auto screen = worldToScreen(context, m_points[i])) {
            drawHandle(list, *screen, color);
        }
    }
    if (!m_points.empty() && cursor) {
        drawWorldLine(list, context, m_points.back(), *cursor, color);
    }

    return context.mouseFree;
}

void BlockoutToolGizmo::cancel()
{
    m_phase = Phase::Idle;
    m_points.clear();
    m_height = 0.0f;
}

} // namespace yqlora::editor
