#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>

namespace yqlora {

// Оси, вокруг которых или вдоль которых движется узел: свои или мира.
enum class AxisSpace : std::uint8_t {
    Self,
    World,
};

inline constexpr float kDefaultRotatorSpeed = 90.0f;

// Вращение с постоянной скоростью вокруг оси: монета, вентилятор, мельница.
// С кинематическим RigidBody на узле вращается тело и толкает то, что
// задевает.
class YQLORA_API Rotator final : public Component {
public:
    YQLORA_TYPE(Rotator, Component)

    const Vec3& axis() const
    {
        return m_axis;
    }

    // Нулевая ось - не вращается.
    void setAxis(const Vec3& axis)
    {
        m_axis = axis;
    }

    AxisSpace space() const
    {
        return m_space;
    }

    void setSpace(AxisSpace space)
    {
        m_space = space;
    }

    // Градусы в секунду; минус - в другую сторону.
    float speed() const
    {
        return m_speed;
    }

    void setSpeed(float degreesPerSecond)
    {
        m_speed = degreesPerSecond;
    }

protected:
    void onUpdate(float deltaSeconds) override;

private:
    Vec3 m_axis = math::kWorldUp;
    AxisSpace m_space = AxisSpace::Self;
    float m_speed = kDefaultRotatorSpeed;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AxisSpace, "Self", "World")
