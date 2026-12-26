#include "yqlora/render/Camera3D.hpp"

#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>

namespace yqlora {

namespace {

constexpr float kMinNearPlane = 0.001f;
constexpr float kMinPlaneGap = 0.001f;

// Насыщение датчика ISO 100 относительно средней яркости: 78 / 65.
constexpr float kSaturationMargin = 1.2f;

} // namespace

float exposureFactor(float ev100)
{
    return 1.0f / (kSaturationMargin * std::exp2(ev100));
}

float exposureEv(float factor)
{
    return -std::log2(kSaturationMargin * factor);
}

Camera3D::Camera3D(std::string name)
    : Node3D(std::move(name))
{
}

void Camera3D::onEnterScene()
{
    Node3D::onEnterScene();
    if (RenderSystem* render = scene()->system<RenderSystem>()) {
        render->addCamera(*this);
    }
}

void Camera3D::onExitScene()
{
    if (RenderSystem* render = scene()->system<RenderSystem>()) {
        render->removeCamera(*this);
    }
    Node3D::onExitScene();
}

void Camera3D::setFovDegrees(float fov)
{
    m_fovDegrees = std::clamp(fov, kMinCameraFov, kMaxCameraFov);
}

void Camera3D::setClipPlanes(float nearPlane, float farPlane)
{
    assert(nearPlane > 0.0f && farPlane > nearPlane);
    m_near = nearPlane;
    m_far = farPlane;
}

void Camera3D::setNearPlane(float nearPlane)
{
    m_near = std::max(nearPlane, kMinNearPlane);
    m_far = std::max(m_far, m_near + kMinPlaneGap);
}

void Camera3D::setFarPlane(float farPlane)
{
    m_far = std::max(farPlane, m_near + kMinPlaneGap);
}

Mat4 Camera3D::viewMatrix() const
{
    // View это обратное преобразование к положению камеры в мире.
    return glm::inverse(worldMatrix());
}

Mat4 Camera3D::projectionMatrix(float aspect) const
{
    return math::perspective(glm::radians(m_fovDegrees), aspect, m_near, m_far);
}

Camera3D::Ray Camera3D::screenRay(const Vec2& point, const Vec2& screenSize) const
{
    if (screenSize.x <= 0.0f || screenSize.y <= 0.0f) {
        return {worldPosition(), worldForward()};
    }
    // Точка в -1..1 по экрану (y вверх) и направление в осях камеры: угол
    // обзора - вертикальный, по горизонтали - с соотношением сторон.
    const Vec2 ndc(2.0f * point.x / screenSize.x - 1.0f, 1.0f - 2.0f * point.y / screenSize.y);
    const float tangent = std::tan(glm::radians(m_fovDegrees) * 0.5f);
    const float aspect = screenSize.x / screenSize.y;
    const Vec3 local(ndc.x * tangent * aspect, ndc.y * tangent, -1.0f);
    const Vec3 direction = glm::normalize(Vec3(worldMatrix() * Vec4(local, 0.0f)));

    return {worldPosition(), direction};
}

std::optional<Vec2> Camera3D::worldToScreen(const Vec3& point, const Vec2& screenSize) const
{
    const Vec3 local = Vec3(glm::inverse(worldMatrix()) * Vec4(point, 1.0f));
    // Камера смотрит вдоль -Z: впереди точки с отрицательной z.
    if (local.z >= -m_near || screenSize.x <= 0.0f || screenSize.y <= 0.0f) {
        return std::nullopt;
    }
    const float tangent = std::tan(glm::radians(m_fovDegrees) * 0.5f);
    const float aspect = screenSize.x / screenSize.y;
    const Vec2 ndc(local.x / (-local.z * tangent * aspect), local.y / (-local.z * tangent));

    return Vec2((ndc.x + 1.0f) * 0.5f * screenSize.x, (1.0f - ndc.y) * 0.5f * screenSize.y);
}

} // namespace yqlora
