#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Звук выбранного узла в окне сцены: сферы и конус источников, форма и
// край зон отзвука и фона, коробка проб звука. Своей геометрии у них нет,
// без этого не видно, докуда звук слышен и где действует зона.
class AudioGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
