#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Ткань выбранного узла в окне сцены: меш симуляции проволокой (если он
// свой); с кистью закрепления - частицы цветом по весу и шар кисти на
// ткани под курсором, левая кнопка ведёт штрих (одна правка на штрих),
// [ и ] меняют размер, Esc выключает кисть.
class ClothGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
