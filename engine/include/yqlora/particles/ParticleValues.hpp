#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Gradient.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>

namespace yqlora {

// Откуда число модуля частиц: одно значение, случайное между двумя или по
// кривой. Время кривой - доля: у начальных значений частицы - доля
// длительности эффекта в миг её рождения, у значений за время жизни - доля
// прожитого частицей.
enum class ParticleValueMode : std::uint8_t {
    Constant,
    Range,
    Curve,
};

struct ParticleFloat {
    ParticleValueMode mode = ParticleValueMode::Constant;
    float constant = 0.0f;
    float min = 0.0f;
    float max = 0.0f;
    Curve curve;

    bool operator==(const ParticleFloat&) const = default;
};

YQLORA_API ParticleFloat constantValue(float value);
YQLORA_API ParticleFloat rangeValue(float min, float max);
YQLORA_API ParticleFloat curveValue(Curve curve);

// Значение в момент time (доля, 0..1); random - случайное [0, 1) для Range.
YQLORA_API float evaluate(const ParticleFloat& value, float time, float random);

// Откуда цвет частицы: один, случайный между двумя (смесь в линейном RGB)
// или по градиенту, время - как у ParticleFloat.
enum class ParticleColorMode : std::uint8_t {
    Constant,
    Range,
    Gradient,
};

// Цвета - в линейном RGB, альфа - непрозрачность.
struct ParticleColor {
    ParticleColorMode mode = ParticleColorMode::Constant;
    Vec4 color{1.0f};
    Vec4 colorMax{1.0f};
    Gradient gradient;

    bool operator==(const ParticleColor&) const = default;
};

YQLORA_API Vec4 evaluate(const ParticleColor& value, float time, float random);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ParticleValueMode, "Constant", "Range", "Curve")
YQLORA_ENUM_NAMES(yqlora::ParticleColorMode, "Constant", "Range", "Gradient")

YQLORA_RECORD(
    yqlora::ParticleFloat,
    field("mode", &yqlora::ParticleFloat::mode),
    field("constant", &yqlora::ParticleFloat::constant).shownWhen("mode", {"Constant"}),
    field("min", &yqlora::ParticleFloat::min).shownWhen("mode", {"Range"}),
    field("max", &yqlora::ParticleFloat::max).shownWhen("mode", {"Range"}),
    field("curve", &yqlora::ParticleFloat::curve).shownWhen("mode", {"Curve"})
)

YQLORA_RECORD(
    yqlora::ParticleColor,
    field("mode", &yqlora::ParticleColor::mode),
    field("color", &yqlora::ParticleColor::color, PropertyHint::Color).shownWhen("mode", {"Constant", "Range"}),
    field("colorMax", &yqlora::ParticleColor::colorMax, PropertyHint::Color).shownWhen("mode", {"Range"}),
    field("gradient", &yqlora::ParticleColor::gradient).shownWhen("mode", {"Gradient"})
)
