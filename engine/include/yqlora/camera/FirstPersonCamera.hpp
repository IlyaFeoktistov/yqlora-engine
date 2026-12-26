#pragma once

#include "yqlora/camera/LookCamera.hpp"

namespace yqlora {

// Вид от первого лица. Узел рига - ребёнок головы персонажа и стоит там, где
// его поставили относительно родителя: голова двигается - камера с ней, а
// сдвиг узла из кода (присед, покачивание) риг сохраняет. Камера не
// отстаёт от головы: positionSmoothing рига здесь не действует.
// yawNode (тело персонажа) поворачивается по горизонтали вместе с камерой,
// поэтому персонаж смотрит туда же, куда игрок; без него поворачивается
// только риг. Тело поворачивает камера с включённым вводом или повёрнутая
// кодом; иначе камера сама следует за телом, которое поворачивает другой
// (PlayerController по движению, пока активна другая камера).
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
    bool smoothsPosition() const override
    {
        return false;
    }

private:
    NodeRef m_yawNode;
    // Поворот прошлого кадра: изменился - его повернули ввод или код.
    std::optional<float> m_lastYaw;
};

} // namespace yqlora
