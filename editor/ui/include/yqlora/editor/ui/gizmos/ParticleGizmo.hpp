#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Границы живых частиц у эмиттеров выбранного узла и его потомков:
// коробка, в которой сейчас все частицы (по ней их и отсекает рендер).
class ParticleGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
