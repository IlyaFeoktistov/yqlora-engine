#include "yqlora/camera/CameraRig.hpp"

#include "yqlora/camera/CameraSystem.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>

namespace yqlora {

namespace {

CameraSystem* systemOf(const Component& component)
{
    Node* node = component.owner();
    Scene* scene = node ? node->scene() : nullptr;

    return scene ? scene->system<CameraSystem>() : nullptr;
}

} // namespace

void CameraRig::setBlendIn(const CameraBlend& blend)
{
    m_blendIn = {blend.curve, std::max(blend.seconds, 0.0f)};
}

void CameraRig::setFov(float fov)
{
    // 0 - угол камеры; иначе в пределах камеры.
    m_fov = fov <= 0.0f ? 0.0f : std::clamp(fov, kMinCameraFov, kMaxCameraFov);
}

void CameraRig::setPositionSmoothing(float seconds)
{
    m_positionSmoothing = std::max(seconds, 0.0f);
}

void CameraRig::setRotationSmoothing(float seconds)
{
    m_rotationSmoothing = std::max(seconds, 0.0f);
}

const Node3D* CameraRig::targetNode() const
{
    const Node* node = owner();
    const Scene* scene = node ? node->scene() : nullptr;

    return scene ? scene->find<Node3D>(m_target) : nullptr;
}

const Node3D* CameraRig::ownNode() const
{
    return dynamic_cast<const Node3D*>(owner());
}

std::optional<CameraPose> CameraRig::restPose() const
{
    const std::optional<Pose> pose = poseAtRest();
    if (!pose) {
        return std::nullopt;
    }

    return CameraPose{*pose, m_fov};
}

bool CameraRig::advance(float deltaSeconds)
{
    step(deltaSeconds);
    const std::optional<Pose> wanted = wantedPose();
    if (!wanted) {
        return false;
    }
    if (m_snap) {
        m_pose.pose = *wanted;
        m_snap = false;
    } else {
        const float move = smoothsPosition() ? math::halfLifeStep(m_positionSmoothing, deltaSeconds) : 1.0f;
        const float turn = math::halfLifeStep(m_rotationSmoothing, deltaSeconds);
        m_pose.pose = {
            glm::mix(m_pose.pose.position, wanted->position, move),
            glm::slerp(m_pose.pose.rotation, wanted->rotation, turn),
        };
    }
    m_pose.fov = m_fov;

    return true;
}

void CameraRig::onEnable()
{
    // Включённый риг встаёт в позу сразу: сглаживать от старой незачем.
    m_snap = true;
    if (CameraSystem* system = systemOf(*this)) {
        m_enableOrder = system->nextEnableOrder();
    }
}

void CameraRig::onEnterScene()
{
    if (const Node3D* node = ownNode()) {
        m_pose = cameraPoseOf(*node);
    }
    if (CameraSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void CameraRig::onExitScene()
{
    if (CameraSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
