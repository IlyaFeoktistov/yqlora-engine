#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Колёса машины выбранного узла (сама машина или одно из её колёс): обод
// колеса в плоскости машины и ход подвески вверх и вниз от места стоянки.
class VehicleGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
