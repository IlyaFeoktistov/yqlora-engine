#pragma once

#include "yqlora/camera/LookCamera.hpp"

namespace yqlora {

// Вид от первого лица. Узел рига - ребёнок головы персонажа и стоит там, где
// его поставили относительно родителя: голова двигается - камера с ней.
// yawNode (тело персонажа) поворачивается по горизонтали вместе с камерой,
// поэтому персонаж смотрит туда же, куда игрок; без него поворачивается
// только риг.
class YQLORA_API FirstPersonCamera final : public LookCamera {
public:
    YQLORA_TYPE(FirstPersonCamera, LookCamera)

    // Узел, который поворачивается вместе с камерой по горизонтали; не сам
    // узел рига. Его наклон теряется: тело стоит прямо.
    const NodeRef& yawNode() const
    {
        return m_yawNode;
    }

    void setYawNode(const NodeRef& node)
    {
        m_yawNode = node;
    }

protected:
    void step(float deltaSeconds) override;
    std::optional<Pose> wantedPose() const override;
    void onEnterScene() override;

private:
    NodeRef m_yawNode;
    // Положение узла рига относительно родителя при входе в сцену: риг
    // ставит свой узел сам, и сглаженная поза не должна сдвигать его.
    Vec3 m_localPosition{0.0f};
};

} // namespace yqlora
