#pragma once

#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <string_view>

namespace yqlora {

inline constexpr std::string_view kTerrainLayerFileExtension = ".yterrainlayer";

// Сторона одного повтора текстур слоя по умолчанию, метры.
inline constexpr float kDefaultTerrainLayerTiling = 4.0f;
// Меньше сантиметра на повтор текстура уже рябит в пиксель.
inline constexpr float kMinTerrainLayerTiling = 0.01f;

// Слой ландшафта (.yterrainlayer): из чего сделана земля в местах, где у слоя
// вес. Цвет, нормали и упакованная маска (R - шероховатость, G - затенение,
// B - высота для смешивания слоёв: камни выступают из песка), сторона
// повтора текстур в метрах, проекция с трёх сторон на крутых склонах (иначе
// текстура тянется по обрыву) и физический материал: по нему земля под
// колесом скользит и звучит как песок или асфальт.
struct TerrainLayerData {
    static constexpr std::string_view kResourceKind = kinds::kTerrainLayer;

    Ref<TextureAsset> albedo{};
    Ref<TextureAsset> normal{};
    Ref<TextureAsset> mask{};
    float tiling = kDefaultTerrainLayerTiling;
    bool triplanar = false;
    Ref<PhysicsMaterialData> physicsMaterial{};

    bool operator==(const TerrainLayerData&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::TerrainLayerData,
    field("albedo", &yqlora::TerrainLayerData::albedo),
    field("normal", &yqlora::TerrainLayerData::normal),
    field("mask", &yqlora::TerrainLayerData::mask),
    field("tiling", &yqlora::TerrainLayerData::tiling).min(yqlora::kMinTerrainLayerTiling),
    field("triplanar", &yqlora::TerrainLayerData::triplanar),
    field("physicsMaterial", &yqlora::TerrainLayerData::physicsMaterial)
)
