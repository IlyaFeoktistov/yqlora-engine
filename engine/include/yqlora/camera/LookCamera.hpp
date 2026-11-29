#pragma once

#include "yqlora/camera/CameraRig.hpp"

#include <string>

namespace yqlora {

class Input;

// Градусы поворота на единицу сдвига действия обзора: у мыши в стандартных
// действиях 0.1 на точку, то есть 0.1 градуса на точку.
inline constexpr float kDefaultLookSensitivity = 1.0f;
// Градусы в секунду при стике, отклонённом до упора.
inline constexpr float kDefaultLookSpeed = 150.0f;
// Наклон вверх и вниз до почти отвесного: ровно 90 вырождает поворот.
inline constexpr float kDefaultPitchLimit = 89.0f;
inline constexpr float kMaxPitchLimit = 90.0f;

// Риг с обзором по действиям ввода: поворот по LookX, наклон по LookY в
// пределах. Мышь (сдвиг за кадр) поворачивает на sensitivity градусов за
// единицу, стик (отклонение) - со скоростью lookSpeed градусов в секунду,
// поэтому оба не зависят от частоты кадров. Основа FirstPersonCamera и
// FlyCamera.
//
// Поворот yaw - вокруг вертикали мира, 0 - взгляд вдоль -Z, плюс - вправо;
// наклон pitch: плюс - вверх. Начальные берутся из поворота узла рига.
class YQLORA_API LookCamera : public CameraRig {
public:
    YQLORA_TYPE(LookCamera, CameraRig)

    // Выключен - риг ведёт только код (addLook, setYawPitch).
    bool inputEnabled() const
    {
        return m_inputEnabled;
    }

    void setInputEnabled(bool enabled)
    {
        m_inputEnabled = enabled;
    }

    const std::string& lookXAction() const
    {
        return m_lookXAction;
    }

    void setLookXAction(const std::string& action)
    {
        m_lookXAction = action;
    }

    const std::string& lookYAction() const
    {
        return m_lookYAction;
    }

    void setLookYAction(const std::string& action)
    {
        m_lookYAction = action;
    }

    float sensitivity() const
    {
        return m_sensitivity;
    }

    void setSensitivity(float degreesPerUnit);

    float lookSpeed() const
    {
        return m_lookSpeed;
    }

    void setLookSpeed(float degreesPerSecond);

    bool invertY() const
    {
        return m_invertY;
    }

    void setInvertY(bool invert)
    {
        m_invertY = invert;
    }

    // Пределы наклона, градусы; нижний не выше верхнего.
    float minPitch() const
    {
        return m_minPitch;
    }

    void setMinPitch(float degrees);

    float maxPitch() const
    {
        return m_maxPitch;
    }

    void setMaxPitch(float degrees);

    float yaw() const
    {
        return m_yaw;
    }

    float pitch() const
    {
        return m_pitch;
    }

    // Наклон ставится в пределах, поворот приводится к (-180, 180].
    void setYawPitch(float yaw, float pitch);

    // Повернуть на x градусов вправо и наклонить на y вверх: отдача оружия,
    // обзор из своего кода.
    void addLook(float x, float y);

    // Куда риг смотрит по плану, без наклона: вперёд для движения
    // относительно камеры.
    Vec3 forward() const;

protected:
    LookCamera() = default;

    void step(float deltaSeconds) override;
    // Как стоит узел рига: в редакторе его ставят руками.
    std::optional<Pose> poseAtRest() const override;
    void onEnterScene() override;

    // Поворот взгляда из yaw и pitch.
    Quat viewRotation() const;
    // Поворот только по горизонтали.
    Quat yawRotation() const;

    // Ввод сцены рига; nullptr - рига нет в сцене.
    const Input* sceneInput() const;

private:
    bool m_inputEnabled = true;
    std::string m_lookXAction = "LookX";
    std::string m_lookYAction = "LookY";
    float m_sensitivity = kDefaultLookSensitivity;
    float m_lookSpeed = kDefaultLookSpeed;
    bool m_invertY = false;
    float m_minPitch = -kDefaultPitchLimit;
    float m_maxPitch = kDefaultPitchLimit;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
};

// Поворот взгляда из yaw и pitch по соглашению LookCamera.
YQLORA_API Quat lookRotationOf(float yawDegrees, float pitchDegrees);

// Поворот yaw, при котором риг смотрит по плану вдоль direction: 0 - вдоль
// -Z, плюс - вправо. Вертикальное направление даёт 0.
YQLORA_API float yawDegreesOf(const Vec3& direction);
// Наклон pitch для единичного направления: плюс - вверх.
YQLORA_API float pitchDegreesOf(const Vec3& direction);

} // namespace yqlora
