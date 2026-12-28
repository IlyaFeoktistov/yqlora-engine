#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Кисть ландшафта в окне сцены (кисти включены на панели "Ландшафт" и
// выбран ландшафт): круг по земле под курсором - край кисти и где она в
// полную силу; левая кнопка ведёт штрих (одна правка на штрих), [ и ]
// меняют размер, Esc выключает кисти.
class TerrainBrushGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
