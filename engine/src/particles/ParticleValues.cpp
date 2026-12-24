#include "yqlora/particles/ParticleValues.hpp"

#include <glm/common.hpp>

#include <utility>

namespace yqlora {

ParticleFloat constantValue(float value)
{
    ParticleFloat result;
    result.constant = value;

    return result;
}

ParticleFloat rangeValue(float min, float max)
{
    ParticleFloat result;
    result.mode = ParticleValueMode::Range;
    result.min = min;
    result.max = max;

    return result;
}

ParticleFloat curveValue(Curve curve)
{
    ParticleFloat result;
    result.mode = ParticleValueMode::Curve;
    result.curve = std::move(curve);

    return result;
}

float evaluate(const ParticleFloat& value, float time, float random)
{
    switch (value.mode) {
    case ParticleValueMode::Constant: return value.constant;
    case ParticleValueMode::Range: return glm::mix(value.min, value.max, random);
    case ParticleValueMode::Curve: return evaluate(value.curve, time);
    }

    return value.constant;
}

Vec4 evaluate(const ParticleColor& value, float time, float random)
{
    switch (value.mode) {
    case ParticleColorMode::Constant: return value.color;
    case ParticleColorMode::Range: return glm::mix(value.color, value.colorMax, random);
    case ParticleColorMode::Gradient: return evaluate(value.gradient, time);
    }

    return value.color;
}

} // namespace yqlora
