#include "yqlora/camera/FollowCamera.hpp"

#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

std::optional<Pose> FollowCamera::wantedPose() const
{
    const Node3D* target = targetNode();
    const Node3D* node = ownNode();
    if (!target || !node) {
        return std::nullopt;
    }
    const Pose aim = poseOf(target->worldMatrix());
    const bool inTargetAxes = m_offsetSpace == FollowSpace::Target;
    const Vec3 position = aim.position + (inTargetAxes ? aim.rotation * m_offset : m_offset);
    const Quat own = poseOf(node->worldMatrix()).rotation;
    Quat rotation = inTargetAxes ? aim.rotation : own;
    if (m_lookAtTarget) {
        rotation = lookRotation(aim.position - position).value_or(rotation);
    }

    return Pose{position, rotation};
}

} // namespace yqlora
