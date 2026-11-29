#include "yqlora/camera/CameraSystem.hpp"

#include "yqlora/camera/CameraDirector.hpp"
#include "yqlora/camera/CameraRig.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

CameraSystem::CameraSystem(Scene& scene)
    : SceneSystem(scene)
{
}

CameraSystem::~CameraSystem() = default;

void CameraSystem::add(CameraRig& rig)
{
    if (std::ranges::find(m_rigs, &rig) == m_rigs.end()) {
        m_rigs.push_back(&rig);
    }
}

void CameraSystem::remove(const CameraRig& rig)
{
    std::erase(m_rigs, &rig);
}

void CameraSystem::add(CameraDirector& director)
{
    if (std::ranges::find(m_directors, &director) == m_directors.end()) {
        m_directors.push_back(&director);
    }
}

void CameraSystem::remove(const CameraDirector& director)
{
    std::erase(m_directors, &director);
}

void CameraSystem::lateUpdate(float deltaSeconds)
{
    const float unscaledDelta = scene().time().unscaledDelta();
    for (CameraRig* rig : m_rigs) {
        if (!rig->activeAndEnabled()) {
            continue;
        }
        const bool moved = rig->advance(rig->unscaledTime() ? unscaledDelta : deltaSeconds);
        auto* node = dynamic_cast<Node3D*>(rig->owner());
        // Узлом с режиссёром водит режиссёр.
        if (moved && node && !node->getComponent<CameraDirector>()) {
            placeCamera(*node, rig->pose());
        }
    }
    for (CameraDirector* director : m_directors) {
        if (director->activeAndEnabled()) {
            director->direct(m_rigs, deltaSeconds, unscaledDelta);
        }
    }
}

CameraPose cameraPoseOf(const Node3D& node)
{
    const auto* camera = dynamic_cast<const Camera3D*>(&node);

    return {poseOf(node.worldMatrix()), camera ? camera->fovDegrees() : 0.0f};
}

void placeCamera(Node3D& node, const CameraPose& pose)
{
    // Та же поза - не трогать: узел не отмечается изменённым каждый кадр.
    if (poseOf(node.worldMatrix()) != pose.pose) {
        node.setWorldMatrix(worldWithPose(node.worldMatrix(), pose.pose));
    }
    auto* camera = dynamic_cast<Camera3D*>(&node);
    if (camera && pose.fov > 0.0f) {
        camera->setFovDegrees(pose.fov);
    }
}

} // namespace yqlora
