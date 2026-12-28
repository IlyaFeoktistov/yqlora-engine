#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kTerrainFileExtension = ".yterrain";
// Начало файла .yterrain: по нему видно, что файл - ландшафт.
inline constexpr std::string_view kTerrainFileMagic = "YQTERRAN";

// Сторона плитки карт в отсчётах: каждая плитка сжата отдельно, поэтому
// правка кистью пережимает и пишет только свои плитки.
inline constexpr int kTerrainTile = 128;
// Слоёв не больше, чем каналов в двух картах весов RGBA.
inline constexpr int kTerrainWeightChannels = 4;
inline constexpr int kTerrainWeightMaps = 2;
inline constexpr int kMaxTerrainLayers = kTerrainWeightChannels * kTerrainWeightMaps;
// Пределы стороны сетки высот и карты весов (степени двойки).
inline constexpr int kMinTerrainResolution = 256;
inline constexpr int kMaxTerrainResolution = 4096;
inline constexpr int kMinTerrainWeightResolution = 64;
inline constexpr int kMaxTerrainWeightResolution = 4096;
// Новый ландшафт: полкилометра на сторону, отсчёт через метр, километр
// высот (шаг 1.5 см) с запасом вниз под овраги и озёра.
inline constexpr float kDefaultTerrainSize = 512.0f;
inline constexpr int kDefaultTerrainResolution = 512;
inline constexpr int kDefaultTerrainWeightResolution = 512;
inline constexpr float kDefaultTerrainMinHeight = -100.0f;
inline constexpr float kDefaultTerrainMaxHeight = 900.0f;
// Самое большое значение высоты и веса: 16 и 8 бит.
inline constexpr std::uint16_t kMaxTerrainHeightValue = 0xFFFF;
inline constexpr std::uint8_t kFullTerrainWeight = 0xFF;
inline constexpr std::uint8_t kTerrainHole = 1;

// Размеры ландшафта и его слои - поля ресурса, которые видны в инспекторе.
// size - сторона квадрата в метрах; resolution - клеток сетки высот на
// сторону (отсчётов на один больше), weightResolution - текселей карты весов
// на сторону; высоты от minHeight до maxHeight; layers - слои по порядку
// каналов весов.
struct TerrainSettings {
    float size = kDefaultTerrainSize;
    int resolution = kDefaultTerrainResolution;
    int weightResolution = kDefaultTerrainWeightResolution;
    float minHeight = kDefaultTerrainMinHeight;
    float maxHeight = kDefaultTerrainMaxHeight;
    std::vector<Ref<TerrainLayerData>> layers;

    bool operator==(const TerrainSettings&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::TerrainSettings,
    field("size", &yqlora::TerrainSettings::size),
    field("resolution", &yqlora::TerrainSettings::resolution),
    field("weightResolution", &yqlora::TerrainSettings::weightResolution),
    field("minHeight", &yqlora::TerrainSettings::minHeight),
    field("maxHeight", &yqlora::TerrainSettings::maxHeight),
    field("layers", &yqlora::TerrainSettings::layers)
)

namespace yqlora {

// Ресурс ландшафта (.yterrain): размеры, слои и карты. Карты - строки вдоль
// +X, строка за строкой вдоль +Z локальных осей ландшафта; отсчёт (0, 0) -
// его угол. heights и holes - (resolution + 1)^2 отсчётов, в углах клеток;
// у дыры 1 (kTerrainHole), высоты под ней сохраняются. weights - карта на
// слой, weightResolution^2 текселей, сумма весов в текселе -
// kFullTerrainWeight. Ни сцены, ни видеопамяти: только данные.
struct TerrainData {
    static constexpr std::string_view kResourceKind = kinds::kTerrain;

    TerrainSettings settings;
    std::vector<std::uint16_t> heights;
    std::vector<std::uint8_t> holes;
    std::vector<std::vector<std::uint8_t>> weights;

    bool operator==(const TerrainData&) const = default;
};

// Отсчётов сетки высот на сторону.
constexpr int terrainSamples(const TerrainSettings& settings)
{
    return settings.resolution + 1;
}

// Высота в метрах из 16-битного значения и обратно (с округлением и
// прижатием к пределам).
YQLORA_API float terrainHeight(const TerrainSettings& settings, std::uint16_t value);
YQLORA_API std::uint16_t terrainHeightValue(const TerrainSettings& settings, float height);

// true, если размеры годятся ландшафту; иначе false и причина в error.
YQLORA_API bool validTerrainSettings(const TerrainSettings& settings, std::string& error);

// Плоский ландшафт на высоте height без дыр, весь в первом слое.
YQLORA_API TerrainData makeTerrain(const TerrainSettings& settings, float height = 0.0f);

// Одна карта ландшафта для плиток: байты подряд, сторона в значениях и
// байт на значение. Byte - std::uint8_t или const std::uint8_t.
template <typename Byte>
struct TerrainMap {
    std::span<Byte> bytes;
    int side = 0;
    int valueBytes = 0;
};

// Карты в порядке файла: высоты, дыры, веса по слоям. Один список для
// чтения и записи файла; карты уже нужного размера.
YQLORA_API std::vector<TerrainMap<std::uint8_t>> terrainMaps(TerrainData& data);
YQLORA_API std::vector<TerrainMap<const std::uint8_t>> terrainMaps(const TerrainData& data);

// Плиток на сторону карты со стороной side; крайние плитки уже, если
// сторона не делится на kTerrainTile.
constexpr int terrainTilesPerSide(int side)
{
    return (side + kTerrainTile - 1) / kTerrainTile;
}

constexpr int terrainTileCount(int side)
{
    return terrainTilesPerSide(side) * terrainTilesPerSide(side);
}

// Байты плитки tile (номер по строкам плиток) карты: её строки подряд.
YQLORA_API std::size_t terrainTileByteSize(int side, int valueBytes, int tile);
YQLORA_API std::vector<std::uint8_t> terrainTileBytes(const TerrainMap<const std::uint8_t>& map, int tile);
// Обратно: байты плитки на её место в карте (их terrainTileByteSize).
YQLORA_API void setTerrainTileBytes(const TerrainMap<std::uint8_t>& map, int tile, std::span<const std::uint8_t> bytes);

// Заголовок файла: поля TerrainSettings и версия формата.
YQLORA_API nlohmann::json terrainHeaderToJson(const TerrainSettings& settings);

// Ландшафт из байтов файла .yterrain: метка, заголовок, плитки карт, каждая
// сжата zstd. nullopt и причина в error, если это не ландшафт, версия новее
// движка, размеры не годятся или плитка не распаковывается.
YQLORA_API std::optional<TerrainData> terrainFromBytes(std::span<const std::uint8_t> bytes, std::string& error);

class YQLORA_API TerrainLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
