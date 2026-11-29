#pragma once

#include "yqlora/reflection/EnumNames.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cstdint>

namespace yqlora {

// Как величина идёт от начала к концу: Linear - ровно, EaseInOut - плавно
// трогается и плавно встаёт.
enum class Easing : std::uint8_t {
    Linear,
    EaseInOut,
};

namespace math {

// Доля пути по кривой при доле времени t (0..1).
inline float ease(Easing easing, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);

    return easing == Easing::EaseInOut ? glm::smoothstep(0.0f, 1.0f, t) : t;
}

} // namespace math

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::Easing, "Linear", "EaseInOut")
