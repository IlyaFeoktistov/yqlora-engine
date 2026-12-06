#pragma once

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/editor/ShapeHandles.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {
class Node;
class Node3D;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Узел фигуры блокаута вида kind, ещё не в сцене: MeshRenderer с
// materials, BlockoutShape, MeshCollider с source Renderer. Его имя - имя вида.
std::unique_ptr<Node3D> makeBlockoutNode(BlockoutKind kind, const std::vector<ResourceRef>& materials);

// Фигура блокаута для ручек граней (ShapeHandles): у видов, которые
// меряются size (коробка, рампа, клин, лестница), - коробка своих границ в
// осях узла. nullopt у цилиндра, арки, проёма и стены.
std::optional<HandleShape> blockoutHandleShape(const BlockoutShape& shape);

// Ставит фигуре размер из handles и сдвигает её узел так, чтобы середина
// фигуры встала в handles.center: противоположная грань остаётся на месте.
// Фигура и узел - такие, какими были, когда handles получили от
// blockoutHandleShape (перетаскивание каждый кадр возвращает их к началу).
void applyBlockoutHandleShape(BlockoutShape& shape, const HandleShape& handles);

// Вытягивание: из грани handle фигуры source вырастает новая коробка длиной
// length (в осях узла source; меньше kMinBlockoutSize - не вырастает) с
// гранью во всю грань source, вплотную к ней, тем же материалом, тем же
// поворотом и масштабом, с коллайдером; одним шагом отмены, она выбирается.
Node* extrudeBlockout(EditorSession& session, BlockoutShape& source, const ShapeHandle& handle, float length);

// Блок, нарисованный в окне сцены: основание - прямоугольник от from до to
// на плоскости с нормалью normal (через from), высота вдоль нормали. На
// плоскости земли стороны основания - вдоль X и Z мира, на другой - вдоль
// горизонтали плоскости. gridStep больше 0 - углы основания и высота по
// сетке.
struct BlockDraft {
    // Середина основания на поверхности (узел коробки с pivot Bottom).
    Vec3 position{0.0f};
    Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    Vec3 size{1.0f};
};

BlockDraft blockDraft(const Vec3& from, const Vec3& to, const Vec3& normal, float height, float gridStep);

// Коробка по черновику с материалом material и коллайдером, одним шагом
// отмены; она выбирается.
Node* createBlock(EditorSession& session, const BlockDraft& draft, ResourceId material);

// Стена по точкам мира (не меньше двух) одной фигурой Wall: узел в первой
// точке, точки - на земле его родителя. Одним шагом отмены, она выбирается.
Node* createWall(
    EditorSession& session,
    std::span<const Vec3> points,
    bool closed,
    float height,
    float thickness,
    ResourceId material
);

} // namespace yqlora::editor
