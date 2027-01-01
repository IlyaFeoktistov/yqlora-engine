#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Зоны ветра выбранного узла в окне сцены: форма и край перехода, стрелка,
// куда дует, длиной в скорость. Само поле - канал отладки "wind.field".
class WindGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
