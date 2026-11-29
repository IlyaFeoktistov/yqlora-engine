#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>

namespace yqlora {

// Где камера и куда смотрит: положение и поворот в мире и угол обзора по
// вертикали, градусы; 0 - свой угол камеры не меняется.
struct CameraPose {
    Pose pose;
    float fov = 0.0f;

    bool operator==(const CameraPose&) const = default;
};

// Как камера идёт от одной позы к другой: Cut - сразу, Linear - ровно,
// EaseInOut - плавно трогается и плавно встаёт.
enum class CameraBlendCurve : std::uint8_t {
    Cut,
    Linear,
    EaseInOut,
};

inline constexpr float kDefaultCameraBlendSeconds = 1.0f;

// Переход камеры: кривая и длительность, секунды.
struct CameraBlend {
    CameraBlendCurve curve = CameraBlendCurve::EaseInOut;
    float seconds = kDefaultCameraBlendSeconds;

    bool operator==(const CameraBlend&) const = default;
};

// Доля пройденного пути перехода blend через elapsed секунд, 0..1: у Cut и
// перехода без длительности - сразу 1.
YQLORA_API float cameraBlendProgress(const CameraBlend& blend, float elapsed);

// Между a и b на долю t: положение по прямой, поворот по дуге, угол обзора
// по прямой (оба угла заданы).
YQLORA_API CameraPose blendCameraPoses(const CameraPose& a, const CameraPose& b, float t);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::CameraBlendCurve, "Cut", "Linear", "EaseInOut")

YQLORA_RECORD(
    yqlora::CameraBlend,
    field("curve", &yqlora::CameraBlend::curve),
    field("seconds", &yqlora::CameraBlend::seconds)
)
