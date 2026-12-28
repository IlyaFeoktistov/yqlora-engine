#pragma once

#include <glm/gtc/epsilon.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cmath>

namespace yqlora {

// Математика движка - это glm, и она часть публичного API: движок и игры
// вызывают функции glm напрямую (glm::normalize, glm::dot...). Свои типы не
// пишем: glm проверен, совпадает с раскладкой данных в шейдерах и умеет SIMD.
// Алиасы ниже - короткие имена типов, а не прослойка для замены библиотеки.
using Vec2 = glm::vec2;
using Vec3 = glm::vec3;
using Vec4 = glm::vec4;
using IVec2 = glm::ivec2;
using IVec3 = glm::ivec3;
using IVec4 = glm::ivec4;
using Quat = glm::quat;
using Mat3 = glm::mat3;
using Mat4 = glm::mat4;

// Только то, чего в glm нет в нужном движку виде.
namespace math {

// Направление вверх в мире: система координат правая, +Y вверх, взгляд вдоль -Z.
inline constexpr Vec3 kWorldUp{0.0f, 1.0f, 0.0f};
inline constexpr Vec3 kWorldForward{0.0f, 0.0f, -1.0f};

// Допуск для сравнения результатов вычислений с плавающей точкой.
inline constexpr float kEpsilon = 1e-4f;

// Половина: середина отрезка, доля выравнивания по центру.
inline constexpr float kHalf = 0.5f;

// Полный оборот в градусах.
inline constexpr float kFullTurnDegrees = 360.0f;

// Точка point после двумерного преобразования transform (столбцы glm,
// третий - сдвиг).
inline Vec2 transformPoint(const Mat3& transform, const Vec2& point)
{
    return Vec2(transform * Vec3(point, 1.0f));
}

// Доля пути к цели за deltaSeconds при сглаживании, у которого до половины
// пути halfLifeSeconds: одна и та же при любой частоте кадров. halfLife 0 и
// меньше - сразу весь путь.
inline float halfLifeStep(float halfLifeSeconds, float deltaSeconds)
{
    return halfLifeSeconds > 0.0f ? 1.0f - std::exp2(-deltaSeconds / halfLifeSeconds) : 1.0f;
}

// current идёт к target не дальше maxStep: разгон и торможение с
// постоянным ускорением.
inline Vec3 moveTowards(const Vec3& current, const Vec3& target, float maxStep)
{
    const Vec3 difference = target - current;
    const float distance = glm::length(difference);
    if (distance <= maxStep || distance == 0.0f) {
        return target;
    }

    return current + difference * (maxStep / distance);
}

// Кубический сплайн Эрмита на отрезке: значения start и end на концах,
// касательные startTangent и endTangent, приведённые к отрезку (изменение на
// весь отрезок), s - доля отрезка 0..1. Так считаются кривые (Curve) и
// сплайны (Spline).
template <typename T>
T hermite(const T& start, const T& startTangent, const T& end, const T& endTangent, float s)
{
    const float s2 = s * s;
    const float s3 = s2 * s;
    const float h00 = 2.0f * s3 - 3.0f * s2 + 1.0f;
    const float h10 = s3 - 2.0f * s2 + s;
    const float h01 = -2.0f * s3 + 3.0f * s2;
    const float h11 = s3 - s2;

    return start * h00 + startTangent * h10 + end * h01 + endTangent * h11;
}

// Производная hermite по доле отрезка s.
template <typename T>
T hermiteDerivative(const T& start, const T& startTangent, const T& end, const T& endTangent, float s)
{
    const float s2 = s * s;
    const float d00 = 6.0f * s2 - 6.0f * s;
    const float d10 = 3.0f * s2 - 4.0f * s + 1.0f;
    const float d01 = -6.0f * s2 + 6.0f * s;
    const float d11 = 3.0f * s2 - 2.0f * s;

    return start * d00 + startTangent * d10 + end * d01 + endTangent * d11;
}

// Угол в градусах, приведённый к (-180, 180]: разность двух таких углов
// после приведения - кратчайший поворот от одного к другому.
inline float wrapDegrees(float degrees)
{
    constexpr float kHalfTurn = kFullTurnDegrees * kHalf;
    const float wrapped = std::remainder(degrees, kFullTurnDegrees);

    return wrapped == -kHalfTurn ? kHalfTurn : wrapped;
}

// Перспективная проекция по соглашению движка для всех графических API:
// правая система, глубина клипа от 0 (ближняя плоскость) до 1 (дальняя).
// Под свой API её приводит бэкенд (OpenGL - в шейдере, см. rendering.md).
inline Mat4 perspective(float fovYRadians, float aspect, float nearPlane, float farPlane)
{
    return glm::perspectiveRH_ZO(fovYRadians, aspect, nearPlane, farPlane);
}

// Векторы равны с точностью до epsilon по каждой координате.
template <glm::length_t Size>
bool nearlyEqual(const glm::vec<Size, float>& a, const glm::vec<Size, float>& b, float epsilon = kEpsilon)
{
    return glm::all(glm::epsilonEqual(a, b, epsilon));
}

// Цвет из sRGB, в котором его выбирает человек, в линейный RGB, в котором
// считается свет. Точная кривая sRGB (IEC 61966-2-1), а не степень 2.2.
inline float srgbToLinear(float value)
{
    constexpr float kLinearSegmentEnd = 0.04045f;
    constexpr float kLinearSlope = 12.92f;
    constexpr float kOffset = 0.055f;
    constexpr float kGamma = 2.4f;
    if (value <= kLinearSegmentEnd) {
        return value / kLinearSlope;
    }

    return std::pow((value + kOffset) / (1.0f + kOffset), kGamma);
}

inline Vec3 srgbToLinear(const Vec3& color)
{
    return {srgbToLinear(color.r), srgbToLinear(color.g), srgbToLinear(color.b)};
}

// Альфа не цвет и не меняется.
inline Vec4 srgbToLinear(const Vec4& color)
{
    return {srgbToLinear(Vec3(color)), color.a};
}

// Яркость линейного цвета по весам Rec. 709 (они же у sRGB).
inline float luminance(const Vec3& linear)
{
    return glm::dot(linear, Vec3(0.2126f, 0.7152f, 0.0722f));
}

// Обратное к srgbToLinear: линейное значение 0..1 в sRGB для показа.
inline float linearToSrgb(float value)
{
    constexpr float kLinearSegmentEnd = 0.0031308f;
    constexpr float kLinearSlope = 12.92f;
    constexpr float kOffset = 0.055f;
    constexpr float kGamma = 2.4f;
    if (value <= kLinearSegmentEnd) {
        return value * kLinearSlope;
    }

    return (1.0f + kOffset) * std::pow(value, 1.0f / kGamma) - kOffset;
}

inline Vec3 linearToSrgb(const Vec3& color)
{
    return {linearToSrgb(color.r), linearToSrgb(color.g), linearToSrgb(color.b)};
}

} // namespace math

} // namespace yqlora
