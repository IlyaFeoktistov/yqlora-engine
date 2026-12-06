#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Где Interactor выбранного узла ищет предметы: луч Look от камеры на
// distance или конус Nearby перед узлом (края и дуга на distance).
class InteractionGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
