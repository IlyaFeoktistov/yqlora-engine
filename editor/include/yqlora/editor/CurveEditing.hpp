#pragma once

#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Gradient.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"

#include <cstddef>
#include <optional>

namespace yqlora::editor {

// Правка ключей кривых и градиентов: то, что делают их поля в инспекторе
// (и потом панель анимации), без ImGui. Ключи всегда остаются по
// возрастанию времени; функции, которые двигают ключ, возвращают его новый
// номер.

// Окно поля кривой: какие время и значения видны. Время кривых частиц -
// доля, 0..1; значения - от наименьшего до наибольшего на кривой, с запасом,
// и не уже kMinCurveSpan.
struct CurveView {
    float timeMin = 0.0f;
    float timeMax = 1.0f;
    float valueMin = 0.0f;
    float valueMax = 1.0f;

    // Точка кривой (время, значение) в доли окна 0..1 по обеим осям и
    // обратно; значение растёт вверх, доля по Y - вниз, как у экрана.
    Vec2 toShare(const Vec2& point) const;
    Vec2 fromShare(const Vec2& share) const;
};

inline constexpr float kMinCurveSpan = 1.0f;

// Окно кривой во времени from..to: значения по ключам и по самой кривой там.
CurveView fitCurveView(const Curve& curve, float from = 0.0f, float to = 1.0f);

// Новый ключ (time, value) с касательной Auto.
std::size_t addCurveKey(Curve& curve, float time, float value);

std::size_t moveCurveKey(Curve& curve, std::size_t index, float time, float value);

void removeCurveKey(Curve& curve, std::size_t index);

// Free начинает с тех наклонов, что кривая имела, чтобы форма не прыгнула.
void setCurveKeyTangent(Curve& curve, std::size_t index, CurveTangent tangent);

// Ключ, чья точка в долях окна view ближе radius (тоже в долях) к share.
std::optional<std::size_t> curveKeyAt(const Curve& curve, const CurveView& view, const Vec2& share, float radius);

// Ключ цвета в time: его цвет - тот, что градиент даёт там сейчас, поэтому
// вид не меняется. То же для ключей прозрачности.
std::size_t addGradientColorKey(Gradient& gradient, float time);
std::size_t addGradientAlphaKey(Gradient& gradient, float time);

std::size_t moveGradientColorKey(Gradient& gradient, std::size_t index, float time);
std::size_t moveGradientAlphaKey(Gradient& gradient, std::size_t index, float time);

void removeGradientColorKey(Gradient& gradient, std::size_t index);
void removeGradientAlphaKey(Gradient& gradient, std::size_t index);

// Значение свойства - кривая или градиент (запись Curve или Gradient):
// такие поля рисуются своими виджетами.
bool isCurveProperty(const Property& property);
bool isGradientProperty(const Property& property);

} // namespace yqlora::editor
