#pragma once

#include "yqlora/math/Pose.hpp"
#include "yqlora/scene/Component.hpp"

#include <utility>

namespace yqlora {

inline constexpr float kDefaultOscillatorPeriod = 2.0f;
inline constexpr Vec3 kDefaultOscillatorAmplitude{0.0f, 0.25f, 0.0f};

// Покачивание по синусу: монета над землёй, буй, маятник. Это добавка к
// позе узла, а не своя поза: вместе с Rotator монета и крутится, и
// качается, а на узле с PathMover или на движущемся родителе качается
// по пути. Сдвиг - в осях узла, наклон - вокруг них; phase сдвигает начало
// колебания (0..1 периода), чтобы одинаковые предметы качались вразнобой.
// С кинематическим RigidBody на узле качается тело.
class YQLORA_API Oscillator final : public Component {
public:
    YQLORA_TYPE(Oscillator, Component)

    // Размах сдвига в одну сторону, м.
    const Vec3& positionAmplitude() const
    {
        return m_positionAmplitude;
    }

    void setPositionAmplitude(const Vec3& meters)
    {
        m_positionAmplitude = meters;
    }

    // Размах наклона в одну сторону, градусы по осям X, Y, Z.
    const Vec3& rotationAmplitude() const
    {
        return m_rotationAmplitude;
    }

    void setRotationAmplitude(const Vec3& degrees)
    {
        m_rotationAmplitude = degrees;
    }

    float period() const
    {
        return m_period;
    }

    void setPeriod(float seconds);

    float phase() const
    {
        return m_phase;
    }

    void setPhase(float share);

    // Крайние положения покачивания в мире вокруг того, где узел был бы без
    // него сейчас (гизмо).
    std::pair<Vec3, Vec3> swingEnds() const;

protected:
    void onUpdate(float deltaSeconds) override;

private:
    // Поза узла без нынешней добавки.
    Pose basePose() const;
    // Добавка при значении синуса wave (-1..1) к позе base.
    Pose poseAt(const Pose& base, float wave) const;

    Vec3 m_positionAmplitude = kDefaultOscillatorAmplitude;
    Vec3 m_rotationAmplitude{0.0f};
    float m_period = kDefaultOscillatorPeriod;
    float m_phase = 0.0f;

    float m_elapsed = 0.0f;
    // Добавка, которую он положил в прошлом кадре: сдвиг в мире и наклон.
    Vec3 m_shift{0.0f};
    Quat m_tilt{1.0f, 0.0f, 0.0f, 0.0f};
};

} // namespace yqlora
