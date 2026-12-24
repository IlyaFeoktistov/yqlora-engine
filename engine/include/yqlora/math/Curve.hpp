#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

// Как кривая выходит из ключа и входит в него.
enum class CurveTangent : std::uint8_t {
    // Плавно через соседние ключи; у крайнего - к соседу.
    Auto,
    // Прямо к соседнему ключу.
    Linear,
    // Ступенька: значение держится до следующего ключа.
    Constant,
    // Свои касательные входа и выхода (inSlope, outSlope).
    Free,
};

struct CurveKey {
    float time = 0.0f;
    float value = 0.0f;
    CurveTangent tangent = CurveTangent::Auto;
    // Наклоны (изменение значения на единицу времени) у Free.
    float inSlope = 0.0f;
    float outSlope = 0.0f;

    bool operator==(const CurveKey&) const = default;
};

// Значение, которое меняется со временем: частицы за время жизни, позже
// дорожки анимации. Ключи по возрастанию времени; отрезок между ключами -
// кубический сплайн Эрмита с касательными ключей, за ключами - крайние
// значения. Без ключей кривая - 0.
struct Curve {
    std::vector<CurveKey> keys;

    bool operator==(const Curve&) const = default;
};

// Значение curve в момент time.
YQLORA_API float evaluate(const Curve& curve, float time);

// Наклоны выхода и входа ключа index, как их видит вычисление: у Auto и
// Linear - по соседям, у Constant - 0, у Free - свои. Для правки
// касательных в редакторе.
YQLORA_API float outSlopeOf(const Curve& curve, std::size_t index);
YQLORA_API float inSlopeOf(const Curve& curve, std::size_t index);

// Ключи по возрастанию времени (ключи с одним временем - в прежнем порядке).
YQLORA_API void sortKeys(Curve& curve);

// Кривая из одного значения.
YQLORA_API Curve constantCurve(float value);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::CurveTangent, "Auto", "Linear", "Constant", "Free")

YQLORA_RECORD(
    yqlora::CurveKey,
    field("time", &yqlora::CurveKey::time),
    field("value", &yqlora::CurveKey::value),
    field("tangent", &yqlora::CurveKey::tangent),
    field("inSlope", &yqlora::CurveKey::inSlope),
    field("outSlope", &yqlora::CurveKey::outSlope)
)

YQLORA_RECORD(yqlora::Curve, field("keys", &yqlora::Curve::keys))
