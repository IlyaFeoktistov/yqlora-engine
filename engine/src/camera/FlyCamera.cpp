#include "yqlora/camera/FlyCamera.hpp"

#include "yqlora/input/Input.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr Vec3 kRightAxis{1.0f, 0.0f, 0.0f};

// current идёт к target не быстрее maxStep.
Vec3 moveTowards(const Vec3& current, const Vec3& target, float maxStep)
{
    const Vec3 difference = target - current;
    const float distance = glm::length(difference);
    if (distance <= maxStep || distance == 0.0f) {
        return target;
    }

    return current + difference * (maxStep / distance);
}

} // namespace

void FlyCamera::setSpeed(float metersPerSecond)
{
    m_speed = std::max(metersPerSecond, 0.0f);
}

void FlyCamera::setSprintMultiplier(float multiplier)
{
    m_sprintMultiplier = std::max(multiplier, 0.0f);
}

void FlyCamera::setAcceleration(float metersPerSecondSquared)
{
    m_acceleration = std::max(metersPerSecondSquared, 0.0f);
}

void FlyCamera::setDeceleration(float metersPerSecondSquared)
{
    m_deceleration = std::max(metersPerSecondSquared, 0.0f);
}

void FlyCamera::teleport(const Vec3& position)
{
    m_position = position;
    m_velocity = Vec3(0.0f);
    snap();
}

void FlyCamera::step(float deltaSeconds)
{
    LookCamera::step(deltaSeconds);
    Vec3 wanted(0.0f);
    if (const Input* input = inputEnabled() ? sceneInput() : nullptr) {
        const Quat view = viewRotation();
        const float vertical = input->actionValue(m_upAction) - input->actionValue(m_downAction);
        Vec3 direction = view * kRightAxis * input->actionValue(m_moveXAction)
                         + view * math::kWorldForward * input->actionValue(m_moveYAction) + math::kWorldUp * vertical;
        // По диагонали не быстрее, чем прямо; стик наполовину - половина скорости.
        if (const float length = glm::length(direction); length > 1.0f) {
            direction /= length;
        }
        const float multiplier = input->isActionDown(m_sprintAction) ? m_sprintMultiplier : 1.0f;
        wanted = direction * m_speed * multiplier;
    }
    const bool speedingUp = glm::length(wanted) > 0.0f;
    m_velocity = moveTowards(m_velocity, wanted, (speedingUp ? m_acceleration : m_deceleration) * deltaSeconds);
    m_position += m_velocity * deltaSeconds;
}

std::optional<Pose> FlyCamera::wantedPose() const
{
    return Pose{m_position, viewRotation()};
}

void FlyCamera::takeNodePosition()
{
    if (const Node3D* node = ownNode()) {
        m_position = node->worldPosition();
    }
    m_velocity = Vec3(0.0f);
}

void FlyCamera::onEnable()
{
    LookCamera::onEnable();
    takeNodePosition();
}

void FlyCamera::onEnterScene()
{
    LookCamera::onEnterScene();
    takeNodePosition();
}

} // namespace yqlora
