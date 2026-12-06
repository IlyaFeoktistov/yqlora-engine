#pragma once

#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/ShapeHandles.hpp"
#include "yqlora/editor/ui/gizmos/Gizmo.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <optional>

namespace yqlora {
class BlockoutShape;
class Node3D;
} // namespace yqlora

namespace yqlora::editor {

// Ручки выбранной фигуры блокаута. На гранях коробки, рампы, клина и
// лестницы: перетаскивание двигает грань (противоположная стоит), по
// сетке, Alt - обе стороны; с Shift из грани вытягивается новая коробка
// длиной в перетаскивание. У стены - ручки её точек на земле узла. Одно
// перетаскивание - один шаг отмены.
class BlockoutGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;

private:
    struct FaceDrag {
        NodeId node = 0;
        ShapeHandle handle;
        HandleShape start;
        Vec3 lineOrigin{0.0f};
        Vec3 lineDirection{0.0f};
        float axisScale = 1.0f;
        float startAlong = 0.0f;
        // Shift в начале: вытягивание, а не перемещение грани.
        bool extrude = false;
        float length = 0.0f;
        ComponentSnapshot before;
        TransformValues nodeBefore;
    };

    struct PointDrag {
        NodeId node = 0;
        std::size_t point = 0;
        ComponentSnapshot before;
    };

    bool drawFaces(GizmoContext& context, Node3D& node, BlockoutShape& shape);
    bool drawPoints(GizmoContext& context, Node3D& node, BlockoutShape& shape);
    void continueFace(GizmoContext& context, Node3D& node, BlockoutShape& shape);
    void finishFace(GizmoContext& context, Node3D& node, BlockoutShape& shape);

    std::optional<FaceDrag> m_face;
    std::optional<PointDrag> m_point;
};

} // namespace yqlora::editor
