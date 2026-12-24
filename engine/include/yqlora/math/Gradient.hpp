#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

// Между ключами градиента: плавный переход или ступенька.
enum class GradientMode : std::uint8_t {
    Blend,
    Fixed,
};

// Цвет в линейном RGB.
struct GradientColorKey {
    float time = 0.0f;
    Vec3 color{1.0f};

    bool operator==(const GradientColorKey&) const = default;
};

struct GradientAlphaKey {
    float time = 0.0f;
    float alpha = 1.0f;

    bool operator==(const GradientAlphaKey&) const = default;
};

// Цвет, который меняется со временем (частицы за время жизни): ключи цвета
// и ключи прозрачности отдельно, каждые по возрастанию времени. Цвет
// смешивается в линейном RGB. Без ключей цвета - белый, без ключей
// прозрачности - непрозрачный.
struct Gradient {
    std::vector<GradientColorKey> colors;
    std::vector<GradientAlphaKey> alphas;
    GradientMode mode = GradientMode::Blend;

    bool operator==(const Gradient&) const = default;
};

// Цвет и прозрачность gradient в момент time.
YQLORA_API Vec4 evaluate(const Gradient& gradient, float time);

// Ключи по возрастанию времени.
YQLORA_API void sortKeys(Gradient& gradient);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::GradientMode, "Blend", "Fixed")

YQLORA_RECORD(
    yqlora::GradientColorKey,
    field("time", &yqlora::GradientColorKey::time),
    field("color", &yqlora::GradientColorKey::color, PropertyHint::Color)
)

YQLORA_RECORD(
    yqlora::GradientAlphaKey,
    field("time", &yqlora::GradientAlphaKey::time),
    field("alpha", &yqlora::GradientAlphaKey::alpha).range(0.0f, 1.0f)
)

YQLORA_RECORD(
    yqlora::Gradient,
    field("colors", &yqlora::Gradient::colors),
    field("alphas", &yqlora::Gradient::alphas),
    field("mode", &yqlora::Gradient::mode)
)
