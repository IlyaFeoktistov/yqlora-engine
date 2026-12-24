#include "yqlora/editor/ui/gizmos/ParticleGizmo.hpp"

#include "yqlora/editor/ui/gizmos/GizmoDrawing.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/particles/ParticleEmitter.hpp"
#include "yqlora/scene/Node.hpp"

#include <array>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr std::size_t kBoxCorners = 8;
// Бит номера угла коробки: взять у него max по оси, иначе min.
constexpr std::size_t kCornerX = 1;
constexpr std::size_t kCornerY = 2;
constexpr std::size_t kCornerZ = 4;
// Рёбра коробки - пары углов, отличающихся одним битом.
constexpr std::array<std::pair<std::size_t, std::size_t>, 12> kEdges{{
    {0, 1},
    {2, 3},
    {4, 5},
    {6, 7},
    {0, 2},
    {1, 3},
    {4, 6},
    {5, 7},
    {0, 4},
    {1, 5},
    {2, 6},
    {3, 7},
}};

void drawBox(ImDrawList& list, const GizmoContext& context, const Bounds& bounds, ImU32 color)
{
    std::array<Vec3, kBoxCorners> corners{};
    for (std::size_t c = 0; c < kBoxCorners; ++c) {
        corners[c] = {
            (c & kCornerX) ? bounds.max.x : bounds.min.x,
            (c & kCornerY) ? bounds.max.y : bounds.min.y,
            (c & kCornerZ) ? bounds.max.z : bounds.min.z,
        };
    }
    for (const auto& [a, b] : kEdges) {
        drawWorldLine(list, context, corners[a], corners[b], color);
    }
}

void drawEmitters(ImDrawList& list, const GizmoContext& context, const Node& node, ImU32 color)
{
    for (const ParticleEmitter* emitter : node.getComponents<ParticleEmitter>()) {
        if (emitter->particleCount() > 0) {
            drawBox(list, context, emitter->bounds(), color);
        }
    }
    for (const auto& child : node.children()) {
        drawEmitters(list, context, *child, color);
    }
}

} // namespace

bool ParticleGizmo::draw(GizmoContext& context)
{
    const Node* node = context.session.selectedNode();
    if (!node) {
        return false;
    }
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.PushClipRect(
        context.origin,
        ImVec2(context.origin.x + context.size.x, context.origin.y + context.size.y),
        true
    );
    drawEmitters(list, context, *node, toImU32(context.theme.colors().particleGizmo));
    list.PopClipRect();

    return false;
}

} // namespace yqlora::editor
