#include "yqlora/audio/AcousticMaterial.hpp"

#include "yqlora/physics/PhysicsMaterialData.hpp"

namespace yqlora {

namespace {

AcousticMaterial fromVectors(const Vec3& absorption, float scattering, const Vec3& transmission)
{
    return {
        .absorption = {absorption.x, absorption.y, absorption.z},
        .scattering = scattering,
        .transmission = {transmission.x, transmission.y, transmission.z},
    };
}

// Значения из таблицы материалов Steam Audio: поглощение, рассеяние,
// пропускание. Камень - их Rock, ткань - Carpet, земля - Gravel.
constexpr float kScattering = 0.05f;
constexpr Vec3 kWoodAbsorption{0.11f, 0.07f, 0.06f};
constexpr Vec3 kWoodTransmission{0.070f, 0.014f, 0.005f};
constexpr Vec3 kStoneAbsorption{0.13f, 0.20f, 0.24f};
constexpr Vec3 kStoneTransmission{0.015f, 0.002f, 0.001f};
constexpr Vec3 kGlassAbsorption{0.06f, 0.03f, 0.02f};
constexpr Vec3 kGlassTransmission{0.060f, 0.044f, 0.011f};
constexpr Vec3 kMetalAbsorption{0.20f, 0.07f, 0.06f};
constexpr Vec3 kMetalTransmission{0.200f, 0.025f, 0.010f};
constexpr Vec3 kFabricAbsorption{0.24f, 0.69f, 0.73f};
constexpr Vec3 kFabricTransmission{0.020f, 0.005f, 0.003f};
constexpr Vec3 kEarthAbsorption{0.60f, 0.70f, 0.80f};
constexpr Vec3 kEarthTransmission{0.031f, 0.012f, 0.008f};

} // namespace

AcousticMaterial acousticMaterialOf(const PhysicsMaterialData& material)
{
    switch (material.acoustic) {
    case AcousticPreset::Generic: return fromVectors(kGenericAbsorption, kGenericScattering, kGenericTransmission);
    case AcousticPreset::Wood: return fromVectors(kWoodAbsorption, kScattering, kWoodTransmission);
    case AcousticPreset::Stone: return fromVectors(kStoneAbsorption, kScattering, kStoneTransmission);
    case AcousticPreset::Glass: return fromVectors(kGlassAbsorption, kScattering, kGlassTransmission);
    case AcousticPreset::Metal: return fromVectors(kMetalAbsorption, kScattering, kMetalTransmission);
    case AcousticPreset::Fabric: return fromVectors(kFabricAbsorption, kScattering, kFabricTransmission);
    case AcousticPreset::Earth: return fromVectors(kEarthAbsorption, kScattering, kEarthTransmission);
    case AcousticPreset::Custom: return fromVectors(material.absorption, material.scattering, material.transmission);
    }

    return fromVectors(kGenericAbsorption, kGenericScattering, kGenericTransmission);
}

} // namespace yqlora
