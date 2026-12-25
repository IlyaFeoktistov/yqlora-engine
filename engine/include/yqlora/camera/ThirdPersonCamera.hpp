#pragma once

#include "yqlora/camera/LookCamera.hpp"
#include "yqlora/scene/Layers.hpp"

#include <string>

namespace yqlora {

// Опора камеры над целью: голова человека ростом 1.8 м, оси мира.
inline constexpr Vec3 kDefaultPivotOffset{0.0f, 1.6f, 0.0f};
inline constexpr float kDefaultOrbitDistance = 4.0f;
inline constexpr float kDefaultMinOrbitDistance = 1.0f;
inline constexpr float kDefaultMaxOrbitDistance = 10.0f;
// Метры за шаг колеса и метры в секунду при крестовине.
inline constexpr float kDefaultZoomStep = 0.5f;
inline constexpr float kDefaultZoomSpeed = 4.0f;
// Наклон орбиты: сверху почти до отвеса, снизу - немного под опору.
inline constexpr float kDefaultOrbitMinPitch = -70.0f;
inline constexpr float kDefaultOrbitMaxPitch = 30.0f;
// Секунды до половины пути при возврате за спину и при отдалении от стены.
inline constexpr float kDefaultRecenterTime = 0.5f;
inline constexpr float kDefaultCollisionRecovery = 0.3f;
inline constexpr float kDefaultCollisionRadius = 0.2f;

// Камера от третьего лица: орбита вокруг опоры над целью. Обзор - как у
// LookCamera, дистанция - в пределах, с приближением по zoomAction, сдвиг за
// плечо, возврат за спину цели после recenterDelay без обзора. Стены:
// сфера collisionRadius протягивается от опоры к месту камеры; попадание
// приближает камеру в том же кадре, отдаляется она сглаженно. Тела самой
// цели протягивание не видит. positionSmoothing рига сглаживает опору, а
// не камеру: стена приближает камеру и при отстающей опоре.
class YQLORA_API ThirdPersonCamera final : public LookCamera {
public:
    YQLORA_TYPE(ThirdPersonCamera, LookCamera)

    ThirdPersonCamera();

    // Опора над целью, в осях мира.
    const Vec3& pivotOffset() const
    {
        return m_pivotOffset;
    }

    void setPivotOffset(const Vec3& offset)
    {
        m_pivotOffset = offset;
    }

    // Дистанция, которую просят игрок и код; стена может приблизить камеру.
    float distance() const
    {
        return m_distance;
    }

    void setDistance(float meters);

    float minDistance() const
    {
        return m_minDistance;
    }

    void setMinDistance(float meters);

    float maxDistance() const
    {
        return m_maxDistance;
    }

    void setMaxDistance(float meters);

    const std::string& zoomAction() const
    {
        return m_zoomAction;
    }

    void setZoomAction(const std::string& action)
    {
        m_zoomAction = action;
    }

    float zoomStep() const
    {
        return m_zoomStep;
    }

    void setZoomStep(float meters);

    float zoomSpeed() const
    {
        return m_zoomSpeed;
    }

    void setZoomSpeed(float metersPerSecond);

    // Сдвиг камеры вправо от опоры (влево - минус), м.
    float shoulderOffset() const
    {
        return m_shoulderOffset;
    }

    void setShoulderOffset(float meters)
    {
        m_shoulderOffset = meters;
    }

    // Секунды без обзора до возврата за спину цели; 0 - не возвращается.
    float recenterDelay() const
    {
        return m_recenterDelay;
    }

    void setRecenterDelay(float seconds);

    float recenterTime() const
    {
        return m_recenterTime;
    }

    void setRecenterTime(float seconds);

    float collisionRadius() const
    {
        return m_collisionRadius;
    }

    void setCollisionRadius(float meters);

    LayerMask collisionMask() const
    {
        return m_collisionMask;
    }

    void setCollisionMask(LayerMask mask)
    {
        m_collisionMask = mask;
    }

    float collisionRecovery() const
    {
        return m_collisionRecovery;
    }

    void setCollisionRecovery(float seconds);

    // Дистанция сейчас, после стен, м.
    float currentDistance() const
    {
        return m_current;
    }

protected:
    void step(float deltaSeconds) override;
    std::optional<Pose> wantedPose() const override;
    std::optional<Pose> poseAtRest() const override;
    bool smoothsPosition() const override
    {
        return false;
    }

    void onEnterScene() override;

private:
    // Куда от опоры стоит камера и сколько из пути свободно от стен.
    struct Orbit {
        Vec3 direction;
        float clear = 0.0f;
    };

    // Орбита на расстоянии distance от опоры.
    Orbit orbitFrom(const Vec3& pivot, const Quat& view, const Node3D& target, float distance) const;
    void zoom(float deltaSeconds);
    void recenter(float deltaSeconds, const Node3D& target);

    Vec3 m_pivotOffset = kDefaultPivotOffset;
    float m_distance = kDefaultOrbitDistance;
    float m_minDistance = kDefaultMinOrbitDistance;
    float m_maxDistance = kDefaultMaxOrbitDistance;
    std::string m_zoomAction = "Zoom";
    float m_zoomStep = kDefaultZoomStep;
    float m_zoomSpeed = kDefaultZoomSpeed;
    float m_shoulderOffset = 0.0f;
    float m_recenterDelay = 0.0f;
    float m_recenterTime = kDefaultRecenterTime;
    float m_collisionRadius = kDefaultCollisionRadius;
    LayerMask m_collisionMask = kAllLayers;
    float m_collisionRecovery = kDefaultCollisionRecovery;

    Vec3 m_pivot{0.0f};
    // Расстояние, которое плавно догоняет distance после колеса: в обе
    // стороны одинаково, а не скачком, как к стене.
    float m_zoomed = kDefaultOrbitDistance;
    float m_current = 0.0f;
    std::optional<Pose> m_pose;
    // Обзор в конце прошлого шага: другой в начале - его двигали.
    float m_lastYaw = 0.0f;
    float m_lastPitch = 0.0f;
    float m_idleSeconds = 0.0f;
};

} // namespace yqlora
