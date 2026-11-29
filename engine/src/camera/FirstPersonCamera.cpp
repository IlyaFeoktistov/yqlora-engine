#include "yqlora/camera/FirstPersonCamera.hpp"

#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

namespace yqlora {

void FirstPersonCamera::step(float deltaSeconds)
{
    LookCamera::step(deltaSeconds);
    Node* own = owner();
    Scene* scene = own ? own->scene() : nullptr;
    Node3D* body = scene ? scene->find<Node3D>(m_yawNode) : nullptr;
    if (!body || body == own) {
        return;
    }
    const Pose pose = poseOf(body->worldMatrix());
    const Quat yaw = yawRotation();
    // Тот же поворот - не трогать: узел не отмечается изменённым каждый кадр.
    if (pose.rotation != yaw) {
        body->setWorldMatrix(worldWithPose(body->worldMatrix(), {pose.position, yaw}));
    }
}

std::optional<Pose> FirstPersonCamera::wantedPose() const
{
    const Node3D* node = ownNode();
    if (!node) {
        return std::nullopt;
    }
    const auto* parent = dynamic_cast<const Node3D*>(node->parent());
    const Vec3 position = parent ? parent->toWorld(m_localPosition) : m_localPosition;

    return Pose{position, viewRotation()};
}

void FirstPersonCamera::onEnterScene()
{
    LookCamera::onEnterScene();
    if (const Node3D* node = ownNode()) {
        m_localPosition = node->transform().position();
    }
}

} // namespace yqlora
