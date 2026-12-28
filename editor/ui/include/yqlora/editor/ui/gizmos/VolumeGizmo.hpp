#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Объёмы выбранного узла в окне сцены: форма и край перехода объёмов
// постобработки и тумана, коробка сетки GI, коробка декали со стрелкой
// проекции. Своей геометрии у них нет, без этого не видно, где они действуют.
class VolumeGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
