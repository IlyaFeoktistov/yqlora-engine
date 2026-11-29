#pragma once

#include "yqlora/camera/LookCamera.hpp"

#include <string>

namespace yqlora {

// Полёт новой камеры, м/с, и во сколько раз быстрее с ускорением.
inline constexpr float kDefaultFlySpeed = 5.0f;
inline constexpr float kDefaultFlySprintMultiplier = 3.0f;
// Разгон и торможение, м/с за секунду: до полной скорости за четверть секунды.
inline constexpr float kDefaultFlyAcceleration = 20.0f;
inline constexpr float kDefaultFlyDeceleration = 20.0f;

// Свободный полёт: вперёд и вбок по MoveY и MoveX (вперёд - куда смотрит,
// с наклоном), вверх и вниз по своим действиям, ускорение по Sprint; обзор -
// как у LookCamera. Наблюдатель, отладка, редактор уровня внутри игры.
class YQLORA_API FlyCamera final : public LookCamera {
public:
    YQLORA_TYPE(FlyCamera, LookCamera)

    const std::string& moveXAction() const
    {
        return m_moveXAction;
    }

    void setMoveXAction(const std::string& action)
    {
        m_moveXAction = action;
    }

    const std::string& moveYAction() const
    {
        return m_moveYAction;
    }

    void setMoveYAction(const std::string& action)
    {
        m_moveYAction = action;
    }

    const std::string& upAction() const
    {
        return m_upAction;
    }

    void setUpAction(const std::string& action)
    {
        m_upAction = action;
    }

    const std::string& downAction() const
    {
        return m_downAction;
    }

    void setDownAction(const std::string& action)
    {
        m_downAction = action;
    }

    const std::string& sprintAction() const
    {
        return m_sprintAction;
    }

    void setSprintAction(const std::string& action)
    {
        m_sprintAction = action;
    }

    float speed() const
    {
        return m_speed;
    }

    void setSpeed(float metersPerSecond);

    float sprintMultiplier() const
    {
        return m_sprintMultiplier;
    }

    void setSprintMultiplier(float multiplier);

    float acceleration() const
    {
        return m_acceleration;
    }

    void setAcceleration(float metersPerSecondSquared);

    float deceleration() const
    {
        return m_deceleration;
    }

    void setDeceleration(float metersPerSecondSquared);

    // Скорость полёта сейчас, м/с.
    const Vec3& velocity() const
    {
        return m_velocity;
    }

    // Перенести камеру сразу, без сглаживания и с нулевой скоростью: риг
    // помнит своё место сам, сдвиг его узла из кода он не видит.
    void teleport(const Vec3& position);

protected:
    void step(float deltaSeconds) override;
    std::optional<Pose> wantedPose() const override;
    void onEnable() override;
    void onEnterScene() override;

private:
    // Встать туда, где сейчас узел рига.
    void takeNodePosition();

    std::string m_moveXAction = "MoveX";
    std::string m_moveYAction = "MoveY";
    std::string m_upAction = "Jump";
    std::string m_downAction = "Crouch";
    std::string m_sprintAction = "Sprint";
    float m_speed = kDefaultFlySpeed;
    float m_sprintMultiplier = kDefaultFlySprintMultiplier;
    float m_acceleration = kDefaultFlyAcceleration;
    float m_deceleration = kDefaultFlyDeceleration;
    Vec3 m_position{0.0f};
    Vec3 m_velocity{0.0f};
};

} // namespace yqlora
