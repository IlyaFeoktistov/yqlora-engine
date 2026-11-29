#include "yqlora/camera/StaticCamera.hpp"

#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

std::optional<Pose> StaticCamera::wantedPose() const
{
    const Node3D* node = ownNode();
    if (!node) {
        return std::nullopt;
    }
    Pose pose = poseOf(node->worldMatrix());
    const Node3D* target = targetNode();
    if (m_lookAtTarget && target) {
        pose.rotation = lookRotation(target->worldPosition() - pose.position).value_or(pose.rotation);
    }

    return pose;
}

} // namespace yqlora
