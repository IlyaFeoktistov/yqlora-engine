#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Кисть растительности в окне сцены (кисть включена на панели
// "Растительность" и выбран узел с Foliage): круг по поверхности под
// курсором; левая кнопка ведёт штрих (одна правка на штрих), [ и ] меняют
// размер, Esc выключает кисть.
class FoliageBrushGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
