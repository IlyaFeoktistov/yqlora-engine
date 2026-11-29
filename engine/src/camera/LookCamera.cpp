#include "yqlora/camera/LookCamera.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr float kHalfTurn = 180.0f;
constexpr float kFullTurn = 360.0f;
constexpr Vec3 kPitchAxis{1.0f, 0.0f, 0.0f};

// Угол в (-180, 180].
float wrapDegrees(float degrees)
{
    const float wrapped = std::remainder(degrees, kFullTurn);

    return wrapped == -kHalfTurn ? kHalfTurn : wrapped;
}

} // namespace

void LookCamera::setSensitivity(float degreesPerUnit)
{
    m_sensitivity = std::max(degreesPerUnit, 0.0f);
}

void LookCamera::setLookSpeed(float degreesPerSecond)
{
    m_lookSpeed = std::max(degreesPerSecond, 0.0f);
}

void LookCamera::setMinPitch(float degrees)
{
    m_minPitch = std::clamp(degrees, -kMaxPitchLimit, kMaxPitchLimit);
    m_maxPitch = std::max(m_maxPitch, m_minPitch);
    m_pitch = std::clamp(m_pitch, m_minPitch, m_maxPitch);
}

void LookCamera::setMaxPitch(float degrees)
{
    m_maxPitch = std::clamp(degrees, -kMaxPitchLimit, kMaxPitchLimit);
    m_minPitch = std::min(m_minPitch, m_maxPitch);
    m_pitch = std::clamp(m_pitch, m_minPitch, m_maxPitch);
}

void LookCamera::setYawPitch(float yaw, float pitch)
{
    m_yaw = wrapDegrees(yaw);
    m_pitch = std::clamp(pitch, m_minPitch, m_maxPitch);
}

void LookCamera::addLook(float x, float y)
{
    setYawPitch(m_yaw + x, m_pitch + y);
}

Vec3 LookCamera::forward() const
{
    const float yaw = glm::radians(m_yaw);

    return {std::sin(yaw), 0.0f, -std::cos(yaw)};
}

Quat LookCamera::yawRotation() const
{
    // Плюс - вправо, то есть по часовой при взгляде сверху: против правила
    // правой руки вокруг +Y.
    return glm::angleAxis(glm::radians(-m_yaw), math::kWorldUp);
}

Quat LookCamera::viewRotation() const
{
    return yawRotation() * glm::angleAxis(glm::radians(m_pitch), kPitchAxis);
}

const Input* LookCamera::sceneInput() const
{
    const Node* node = owner();
    const Scene* scene = node ? node->scene() : nullptr;

    return scene ? &scene->services().input() : nullptr;
}

void LookCamera::step(float deltaSeconds)
{
    const Input* input = m_inputEnabled ? sceneInput() : nullptr;
    if (!input) {
        return;
    }
    const auto look = [&](const std::string& action) {
        return input->actionDelta(action) * m_sensitivity + input->actionRate(action) * m_lookSpeed * deltaSeconds;
    };
    const float y = look(m_lookYAction);
    addLook(look(m_lookXAction), m_invertY ? -y : y);
}

void LookCamera::onEnterScene()
{
    CameraRig::onEnterScene();
    const Node3D* node = ownNode();
    if (!node) {
        return;
    }
    const Vec3 view = poseOf(node->worldMatrix()).rotation * math::kWorldForward;
    const float pitch = glm::degrees(std::asin(std::clamp(view.y, -1.0f, 1.0f)));
    setYawPitch(glm::degrees(std::atan2(view.x, -view.z)), pitch);
}

} // namespace yqlora
