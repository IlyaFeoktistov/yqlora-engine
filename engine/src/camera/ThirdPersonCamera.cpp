#include "yqlora/camera/ThirdPersonCamera.hpp"

#include "yqlora/input/Input.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Камера позади опоры - вдоль +Z взгляда, вправо - вдоль +X.
constexpr Vec3 kBehind{0.0f, 0.0f, 1.0f};
constexpr Vec3 kRight{1.0f, 0.0f, 0.0f};
// Полупериод, за который расстояние догоняет приближение или отдаление
// колесом: шаг колеса проходит плавно, но без заметной задержки.
constexpr float kZoomHalfLife = 0.06f;

} // namespace

ThirdPersonCamera::ThirdPersonCamera()
{
    setMinPitch(kDefaultOrbitMinPitch);
    setMaxPitch(kDefaultOrbitMaxPitch);
}

void ThirdPersonCamera::setDistance(float meters)
{
    m_distance = std::clamp(meters, m_minDistance, m_maxDistance);
}

void ThirdPersonCamera::setMinDistance(float meters)
{
    m_minDistance = std::max(meters, 0.0f);
    m_maxDistance = std::max(m_maxDistance, m_minDistance);
    setDistance(m_distance);
}

void ThirdPersonCamera::setMaxDistance(float meters)
{
    m_maxDistance = std::max(meters, 0.0f);
    m_minDistance = std::min(m_minDistance, m_maxDistance);
    setDistance(m_distance);
}

void ThirdPersonCamera::setZoomStep(float meters)
{
    m_zoomStep = std::max(meters, 0.0f);
}

void ThirdPersonCamera::setZoomSpeed(float metersPerSecond)
{
    m_zoomSpeed = std::max(metersPerSecond, 0.0f);
}

void ThirdPersonCamera::setRecenterDelay(float seconds)
{
    m_recenterDelay = std::max(seconds, 0.0f);
}

void ThirdPersonCamera::setRecenterTime(float seconds)
{
    m_recenterTime = std::max(seconds, 0.0f);
}

void ThirdPersonCamera::setCollisionRadius(float meters)
{
    m_collisionRadius = std::max(meters, 0.0f);
}

void ThirdPersonCamera::setCollisionRecovery(float seconds)
{
    m_collisionRecovery = std::max(seconds, 0.0f);
}

void ThirdPersonCamera::zoom(float deltaSeconds)
{
    const Input* input = inputEnabled() ? sceneInput() : nullptr;
    if (!input) {
        return;
    }
    // От себя (колесо вперёд, крестовина вверх) - ближе.
    const float closer = actionChange(*input, m_zoomAction, m_zoomStep, m_zoomSpeed, deltaSeconds);
    setDistance(m_distance - closer);
}

void ThirdPersonCamera::recenter(float deltaSeconds, const Node3D& target)
{
    const bool looked = yaw() != m_lastYaw || pitch() != m_lastPitch;
    m_idleSeconds = looked ? 0.0f : m_idleSeconds + deltaSeconds;
    if (m_recenterDelay > 0.0f && m_idleSeconds >= m_recenterDelay) {
        const float behind = yawDegreesOf(target.worldForward());
        const float turn = math::wrapDegrees(behind - yaw()) * math::halfLifeStep(m_recenterTime, deltaSeconds);
        setYawPitch(yaw() + turn, pitch());
    }
    m_lastYaw = yaw();
    m_lastPitch = pitch();
}

void ThirdPersonCamera::step(float deltaSeconds)
{
    LookCamera::step(deltaSeconds);
    zoom(deltaSeconds);
    const Node3D* target = targetNode();
    if (!target) {
        m_pose.reset();

        return;
    }
    recenter(deltaSeconds, *target);

    const Vec3 pivot = target->worldPosition() + m_pivotOffset;
    const bool snap = snapping() || !m_pose;
    m_pivot = snap ? pivot : glm::mix(m_pivot, pivot, math::halfLifeStep(positionSmoothing(), deltaSeconds));

    m_zoomed = snap ? m_distance : m_zoomed + (m_distance - m_zoomed) * math::halfLifeStep(kZoomHalfLife, deltaSeconds);
    const Quat view = viewRotation();
    const Orbit orbit = orbitFrom(m_pivot, view, *target, m_zoomed);
    // К стене - сразу, чтобы камера не заглянула в неё; от стены - плавно.
    if (snap || orbit.clear < m_current) {
        m_current = orbit.clear;
    } else {
        m_current += (orbit.clear - m_current) * math::halfLifeStep(m_collisionRecovery, deltaSeconds);
    }
    m_pose = Pose{m_pivot + orbit.direction * m_current, view};
}

ThirdPersonCamera::Orbit ThirdPersonCamera::orbitFrom(
    const Vec3& pivot,
    const Quat& view,
    const Node3D& target,
    float distance
) const
{
    const Vec3 toCamera = view * kBehind * distance + view * kRight * m_shoulderOffset;
    const float length = glm::length(toCamera);
    Orbit orbit{length > 0.0f ? toCamera / length : view * kBehind, length};
    Scene* scene = owner()->scene();
    if (PhysicsWorld* physics = scene ? scene->system<PhysicsWorld>() : nullptr; physics && length > 0.0f) {
        const QueryFilter filter{.mask = m_collisionMask, .ignore = NodeRef{target.id()}};
        if (const auto hit = physics->sphereCast(pivot, m_collisionRadius, orbit.direction, length, filter)) {
            orbit.clear = hit->distance;
        }
    }

    return orbit;
}

std::optional<Pose> ThirdPersonCamera::wantedPose() const
{
    return m_pose;
}

std::optional<Pose> ThirdPersonCamera::poseAtRest() const
{
    const Node3D* target = targetNode();
    const Node3D* node = ownNode();
    if (!target || !node) {
        return std::nullopt;
    }
    // За спиной цели, с наклоном узла рига в пределах орбиты.
    const float nodePitch = pitchDegreesOf(poseOf(node->worldMatrix()).rotation * math::kWorldForward);
    const Quat view = lookRotationOf(
        yawDegreesOf(target->worldForward()),
        std::clamp(nodePitch, minPitch(), maxPitch())
    );
    const Vec3 pivot = target->worldPosition() + m_pivotOffset;
    const Orbit orbit = orbitFrom(pivot, view, *target, m_distance);

    return Pose{pivot + orbit.direction * orbit.clear, view};
}

void ThirdPersonCamera::onEnterScene()
{
    LookCamera::onEnterScene();
    // Начинает за спиной цели.
    if (const Node3D* target = targetNode()) {
        setYawPitch(yawDegreesOf(target->worldForward()), pitch());
    }
    m_pose.reset();
    m_lastYaw = yaw();
    m_lastPitch = pitch();
    m_idleSeconds = 0.0f;
}

} // namespace yqlora
