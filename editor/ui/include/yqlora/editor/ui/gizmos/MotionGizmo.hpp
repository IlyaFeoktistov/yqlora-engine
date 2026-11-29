#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Движение выбранного узла: путь PathMover линией через точки с их
// номерами (0 - начальное положение) и размах Oscillator отрезком между
// крайними положениями.
class MotionGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
