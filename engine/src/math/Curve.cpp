#include "yqlora/math/Curve.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Наклон отрезка от ключа a к ключу b; ключи в одно время - ступенька без наклона.
float segmentSlope(const CurveKey& a, const CurveKey& b)
{
    const float span = b.time - a.time;

    return span > 0.0f ? (b.value - a.value) / span : 0.0f;
}

// Наклон Auto: средний по соседям, а у ключа-вершины (оба соседа по одну
// сторону) - ноль, чтобы кривая не выходила за ключи.
float autoSlope(const Curve& curve, std::size_t index)
{
    const auto& keys = curve.keys;
    if (keys.size() < 2) {
        return 0.0f;
    }
    if (index == 0) {
        return segmentSlope(keys[0], keys[1]);
    }
    if (index + 1 == keys.size()) {
        return segmentSlope(keys[index - 1], keys[index]);
    }
    const CurveKey& before = keys[index - 1];
    const CurveKey& key = keys[index];
    const CurveKey& after = keys[index + 1];
    if ((key.value - before.value) * (after.value - key.value) <= 0.0f) {
        return 0.0f;
    }

    return segmentSlope(before, after);
}

} // namespace

float outSlopeOf(const Curve& curve, std::size_t index)
{
    const CurveKey& key = curve.keys.at(index);
    switch (key.tangent) {
    case CurveTangent::Auto: return autoSlope(curve, index);
    case CurveTangent::Linear: return index + 1 < curve.keys.size() ? segmentSlope(key, curve.keys[index + 1]) : 0.0f;
    case CurveTangent::Constant: return 0.0f;
    case CurveTangent::Free: return key.outSlope;
    }

    return 0.0f;
}

float inSlopeOf(const Curve& curve, std::size_t index)
{
    const CurveKey& key = curve.keys.at(index);
    switch (key.tangent) {
    case CurveTangent::Auto: return autoSlope(curve, index);
    case CurveTangent::Linear: return index > 0 ? segmentSlope(curve.keys[index - 1], key) : 0.0f;
    case CurveTangent::Constant: return 0.0f;
    case CurveTangent::Free: return key.inSlope;
    }

    return 0.0f;
}

float evaluate(const Curve& curve, float time)
{
    const auto& keys = curve.keys;
    if (keys.empty()) {
        return 0.0f;
    }
    if (time <= keys.front().time) {
        return keys.front().value;
    }
    if (time >= keys.back().time) {
        return keys.back().value;
    }
    // Первый ключ позже time: отрезок - от предыдущего до него.
    const auto after = std::ranges::upper_bound(keys, time, {}, &CurveKey::time);
    const auto right = static_cast<std::size_t>(after - keys.begin());
    const std::size_t left = right - 1;
    const CurveKey& a = keys[left];
    const CurveKey& b = keys[right];
    if (a.tangent == CurveTangent::Constant) {
        return a.value;
    }
    const float span = b.time - a.time;
    const float s = (time - a.time) / span;
    const float s2 = s * s;
    const float s3 = s2 * s;
    // Базис Эрмита: значения на концах и касательные, приведённые к отрезку.
    const float h00 = 2.0f * s3 - 3.0f * s2 + 1.0f;
    const float h10 = s3 - 2.0f * s2 + s;
    const float h01 = -2.0f * s3 + 3.0f * s2;
    const float h11 = s3 - s2;

    return h00 * a.value + h10 * outSlopeOf(curve, left) * span + h01 * b.value + h11 * inSlopeOf(curve, right) * span;
}

void sortKeys(Curve& curve)
{
    std::ranges::stable_sort(curve.keys, {}, &CurveKey::time);
}

Curve constantCurve(float value)
{
    return Curve{.keys = {CurveKey{.time = 0.0f, .value = value}}};
}

} // namespace yqlora
