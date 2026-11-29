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

constexpr Vec3 kPitchAxis{1.0f, 0.0f, 0.0f};

} // namespace

float yawDegreesOf(const Vec3& direction)
{
    return glm::degrees(std::atan2(direction.x, -direction.z));
}

float pitchDegreesOf(const Vec3& direction)
{
    return glm::degrees(std::asin(std::clamp(direction.y, -1.0f, 1.0f)));
}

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
    m_yaw = math::wrapDegrees(yaw);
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

Quat lookRotationOf(float yawDegrees, float pitchDegrees)
{
    // Плюс yaw - вправо, то есть по часовой при взгляде сверху: против
    // правила правой руки вокруг +Y.
    return glm::angleAxis(glm::radians(-yawDegrees), math::kWorldUp)
           * glm::angleAxis(glm::radians(pitchDegrees), kPitchAxis);
}

Quat LookCamera::yawRotation() const
{
    return lookRotationOf(m_yaw, 0.0f);
}

Quat LookCamera::viewRotation() const
{
    return lookRotationOf(m_yaw, m_pitch);
}

std::optional<Pose> LookCamera::poseAtRest() const
{
    const Node3D* node = ownNode();
    if (!node) {
        return std::nullopt;
    }

    return poseOf(node->worldMatrix());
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
    setYawPitch(yawDegreesOf(view), pitchDegreesOf(view));
}

} // namespace yqlora
