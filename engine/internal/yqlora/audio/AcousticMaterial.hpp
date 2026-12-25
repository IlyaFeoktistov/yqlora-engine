#pragma once

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Export.hpp"

namespace yqlora {

struct PhysicsMaterialData;

// Звук поверхности по полосам (низкие, средние, высокие): поглощение
// отражённого звука, рассеяние и пропускание сквозь неё.
struct AcousticMaterial {
    AcousticBands absorption{};
    float scattering = 0.0f;
    AcousticBands transmission{};
};

// Звук физического материала: готовые значения его acoustic (таблица
// материалов Steam Audio) или свои у Custom.
YQLORA_API AcousticMaterial acousticMaterialOf(const PhysicsMaterialData& material);

} // namespace yqlora
