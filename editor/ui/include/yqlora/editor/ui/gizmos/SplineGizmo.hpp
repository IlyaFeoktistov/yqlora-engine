#pragma once

#include "yqlora/editor/ComponentSnapshot.hpp"
#include "yqlora/editor/ui/gizmos/Gizmo.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <cstddef>
#include <optional>

namespace yqlora {
class Node3D;
class Spline;
} // namespace yqlora

namespace yqlora::editor {

// Сплайн выбранного узла в окне сцены: кривая, ручки опорных точек и, у
// точек со своими касательными, ручки касательных. Точку тянут по
// поверхности под курсором (мимо поверхностей - по горизонтали на её
// высоте, по сетке с Ctrl); ручка касательной делает точку Free, Alt -
// вход и выход порознь. Ctrl и щелчок по кривой вставляет точку, не меняя
// форму; Delete удаляет выбранную точку. Одно перетаскивание - один шаг
// отмены.
class SplineGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;

private:
    enum class HandleKind : std::uint8_t {
        Point,
        OutTangent,
        InTangent,
    };
    struct Handle {
        std::size_t point = 0;
        HandleKind kind = HandleKind::Point;

        bool operator==(const Handle&) const = default;
    };
    struct Drag {
        NodeId node = 0;
        Handle handle;
        ComponentSnapshot before;
    };

    void continueDrag(GizmoContext& context, Node3D& node, Spline& spline);

    std::optional<Drag> m_drag;
    // Выбранная точка (её удаляет Delete).
    std::optional<std::size_t> m_selected;
    NodeId m_selectedNode = 0;
};

} // namespace yqlora::editor
