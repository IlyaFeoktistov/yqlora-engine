#include "yqlora/editor/ui/gizmos/ClothGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/ClothEditing.hpp"
#include "yqlora/editor/EditorCamera.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/physics/Cloth.hpp"

#include <glm/common.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/matrix.hpp>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace yqlora::editor {

namespace {

// Во сколько раз [ и ] меняют размер кисти.
constexpr float kSizeStep = 1.25f;
constexpr int kCircleSegments = 32;
// Точка частицы на экране, пиксели.
constexpr float kParticleDot = 3.0f;

// Круг шара кисти поперёк взгляда камеры.
void drawBrush(ImDrawList& list, const GizmoContext& context, const Vec3& center, float radius, ImU32 color)
{
    const Mat4 toWorld = glm::inverse(context.view.view);
    const Vec3 right(toWorld[0]);
    const Vec3 up(toWorld[1]);
    const auto pointAt = [&](int segment) {
        const float angle = glm::two_pi<float>() * static_cast<float>(segment) / kCircleSegments;

        return center + (right * std::cos(angle) + up * std::sin(angle)) * radius;
    };
    Vec3 previous = pointAt(0);
    for (int segment = 1; segment <= kCircleSegments; ++segment) {
        const Vec3 next = pointAt(segment);
        drawWorldLine(list, context, previous, next, color);
        previous = next;
    }
}

} // namespace

bool ClothGizmo::draw(GizmoContext& context)
{
    ClothEditing& editing = context.session.clothEditing();
    Cloth* cloth = editing.target();
    if (!cloth) {
        if (editing.stroking()) {
            editing.endStroke();
        }

        return false;
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const bool shownParticles = editing.painting || cloth->simMesh().id != 0;
    if (!shownParticles) {
        return false;
    }
    const ClothParticles& particles = editing.particles();
    if (cloth->simMesh().id != 0) {
        const ImU32 wire = toImU32(colors.clothSimMesh);
        for (const auto& triangle : particles.triangles) {
            for (std::size_t corner = 0; corner < triangle.size(); ++corner) {
                drawWorldLine(
                    list,
                    context,
                    particles.positions[triangle[corner]],
                    particles.positions[triangle[(corner + 1) % triangle.size()]],
                    wire
                );
            }
        }
    }
    if (!editing.painting) {
        return false;
    }
    for (std::size_t i = 0; i < particles.positions.size(); ++i) {
        const std::optional<ImVec2> point = worldToScreen(context, particles.positions[i]);
        if (point) {
            const Vec4 color = glm::mix(colors.clothPinned, colors.clothFree, cloth->pinWeight(static_cast<int>(i)));
            list.AddCircleFilled(*point, kParticleDot, toImU32(color));
        }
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
            editing.painting = false;

            return true;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftBracket)) {
            editing.brush.size = std::max(editing.brush.size / kSizeStep, kMinClothBrushSize);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_RightBracket)) {
            editing.brush.size = std::min(editing.brush.size * kSizeStep, kMaxClothBrushSize);
        }
    }
    const Ray ray = mouseRay(context);
    const std::optional<Vec3> hit = clothHit(particles, ray);
    if (!hit) {
        return editing.stroking();
    }
    if (context.mouseFree && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        editing.beginStroke(ray);
    } else if (editing.stroking()) {
        editing.continueStroke(ray);
    }
    drawBrush(list, context, *hit, editing.brush.size, toImU32(colors.clothBrush));

    // Курсор над тканью - щелчок для кисти, а не для выбора узла.
    return context.mouseFree || editing.stroking();
}

} // namespace yqlora::editor
