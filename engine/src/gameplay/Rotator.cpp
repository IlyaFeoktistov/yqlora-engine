#include "yqlora/gameplay/Rotator.hpp"

#include "yqlora/math/Pose.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

void Rotator::onUpdate(float deltaSeconds)
{
    auto* node = dynamic_cast<Node3D*>(owner());
    const float length = glm::length(m_axis);
    if (!node || length <= 0.0f || m_speed == 0.0f) {
        return;
    }
    const Pose pose = poseOf(node->worldMatrix());
    const Quat turn = glm::angleAxis(glm::radians(m_speed * deltaSeconds), m_axis / length);
    const Quat rotation = m_space == AxisSpace::World ? turn * pose.rotation : pose.rotation * turn;
    node->setWorldMatrix(worldWithPose(node->worldMatrix(), {pose.position, rotation}));
}

} // namespace yqlora
