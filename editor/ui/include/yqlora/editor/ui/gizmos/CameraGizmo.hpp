#pragma once

#include "yqlora/editor/ui/gizmos/Gizmo.hpp"

namespace yqlora::editor {

// Камеры сцены контуром: пирамида обзора и треугольник "верх". У самой камеры
// геометрии нет, без этого её не видно. Риги камер - такой же пирамидой
// там, куда риг поставил бы камеру без ввода (CameraRig::restPose), и
// линией к цели. Выбранный узел - цветом выделения.
class CameraGizmo final : public Gizmo {
public:
    bool draw(GizmoContext& context) override;
};

} // namespace yqlora::editor
