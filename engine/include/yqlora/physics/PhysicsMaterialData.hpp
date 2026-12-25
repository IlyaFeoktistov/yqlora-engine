#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstdint>

namespace yqlora {

// Как сводятся значения двух материалов в контакте. Порядок - старшинство:
// когда режимы материалов разные, берётся более поздний в списке, поэтому
// итог не зависит от того, какое тело первое.
enum class PhysicsCombine : std::uint8_t {
    Average,
    Minimum,
    Multiply,
    Maximum,
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::PhysicsCombine, "Average", "Minimum", "Multiply", "Maximum")

namespace yqlora {

// Как поверхность звучит (готовые значения Steam Audio): сколько звука она
// поглощает и пропускает сквозь себя по трём полосам частот. Custom - свои
// значения материала.
enum class AcousticPreset : std::uint8_t {
    Generic,
    Wood,
    Stone,
    Glass,
    Metal,
    Fabric,
    Earth,
    Custom,
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AcousticPreset, "Generic", "Wood", "Stone", "Glass", "Metal", "Fabric", "Earth", "Custom")

namespace yqlora {

// Трение и упругость по умолчанию: дерево или камень, ничего не отскакивает.
inline constexpr float kDefaultFriction = 0.6f;
inline constexpr float kDefaultRestitution = 0.0f;
// Упругость 1 - удар без потери скорости; больше - тело набирало бы энергию.
inline constexpr float kMaxRestitution = 1.0f;
// Звук обычной поверхности (Generic у Steam Audio): начальные свои значения.
inline constexpr Vec3 kGenericAbsorption{0.10f, 0.20f, 0.30f};
inline constexpr float kGenericScattering = 0.05f;
inline constexpr Vec3 kGenericTransmission{0.100f, 0.050f, 0.030f};

// Ресурс физического материала (.yphysmat и встроенный): поверхность
// коллайдера в контактах и для звука. Трение - коэффициент Кулона (0 - лёд
// без трения, 1 и больше - резина), упругость - доля скорости удара, с
// которой тело отскакивает. Звук: готовый вариант acoustic или свои доли
// по полосам (низкие, средние, высокие) - поглощение отражённого звука,
// рассеяние и пропускание сквозь стену. Одна поверхность - один материал
// и для физики, и для звука.
struct PhysicsMaterialData {
    static constexpr std::string_view kResourceKind = kinds::kPhysicsMaterial;

    float friction = kDefaultFriction;
    float restitution = kDefaultRestitution;
    PhysicsCombine frictionCombine = PhysicsCombine::Average;
    PhysicsCombine restitutionCombine = PhysicsCombine::Average;
    AcousticPreset acoustic = AcousticPreset::Generic;
    Vec3 absorption = kGenericAbsorption;
    float scattering = kGenericScattering;
    Vec3 transmission = kGenericTransmission;

    bool operator==(const PhysicsMaterialData&) const = default;
};

// Трение не меньше 0, упругость в [0, kMaxRestitution], доли звука в [0, 1].
YQLORA_API PhysicsMaterialData sanitized(const PhysicsMaterialData& material);

// Режим пары: старший из двух (см. PhysicsCombine).
YQLORA_API PhysicsCombine combineMode(PhysicsCombine first, PhysicsCombine second);

YQLORA_API float combineValues(float first, float second, PhysicsCombine mode);

YQLORA_API float combinedFriction(const PhysicsMaterialData& first, const PhysicsMaterialData& second);
YQLORA_API float combinedRestitution(const PhysicsMaterialData& first, const PhysicsMaterialData& second);

} // namespace yqlora

YQLORA_RECORD(
    yqlora::PhysicsMaterialData,
    field("friction", &yqlora::PhysicsMaterialData::friction).min(0.0f),
    field("restitution", &yqlora::PhysicsMaterialData::restitution).range(0.0f, yqlora::kMaxRestitution),
    field("frictionCombine", &yqlora::PhysicsMaterialData::frictionCombine),
    field("restitutionCombine", &yqlora::PhysicsMaterialData::restitutionCombine),
    field("acoustic", &yqlora::PhysicsMaterialData::acoustic),
    field("absorption", &yqlora::PhysicsMaterialData::absorption).range(0.0f, 1.0f).shownWhen("acoustic", {"Custom"}),
    field("scattering", &yqlora::PhysicsMaterialData::scattering).range(0.0f, 1.0f).shownWhen("acoustic", {"Custom"}),
    field("transmission", &yqlora::PhysicsMaterialData::transmission)
        .range(0.0f, 1.0f)
        .shownWhen("acoustic", {"Custom"})
)
