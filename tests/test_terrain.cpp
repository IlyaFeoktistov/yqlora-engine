#include <doctest/doctest.h>

#include <yqlora/core/FileFormat.hpp>
#include <yqlora/import/HeightImage.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/resource/ByteStream.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace yqlora;

namespace {

constexpr ResourceId kSand = 11;
constexpr ResourceId kRock = 12;

// Ландшафт поменьше: 257 отсчётов - три плитки на сторону (последняя в
// один отсчёт), карта весов 64 - одна плитка.
TerrainSettings smallSettings()
{
    TerrainSettings settings;
    settings.size = 64.0f;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.layers = {{kSand}, {kRock}};

    return settings;
}

// Неровный ландшафт: высоты по формуле, дыра в углу, камень на половине.
TerrainData bumpyTerrain()
{
    TerrainData data = makeTerrain(smallSettings());
    const int samples = terrainSamples(data.settings);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = static_cast<std::uint16_t>(x * 97 + z * 31);
        }
    }
    data.holes[0] = kTerrainHole;
    data.holes[static_cast<std::size_t>(samples * samples - 1)] = kTerrainHole;
    const int texels = data.settings.weightResolution;
    for (int i = 0; i < texels * texels / 2; ++i) {
        data.weights[0][static_cast<std::size_t>(i)] = 0;
        data.weights[1][static_cast<std::size_t>(i)] = kFullTerrainWeight;
    }

    return data;
}

std::optional<TerrainData> roundTrip(const TerrainData& data, std::string& error)
{
    TerrainFileWriter writer;
    const auto bytes = writer.bytes(data);
    REQUIRE(bytes);

    return terrainFromBytes(*bytes, error);
}

} // namespace

TEST_CASE("Terrain: heights in metres map onto 16 bits over the range and back within a step")
{
    const TerrainSettings settings;
    CHECK(terrainHeightValue(settings, settings.minHeight) == 0);
    CHECK(terrainHeightValue(settings, settings.maxHeight) == kMaxTerrainHeightValue);
    CHECK(terrainHeightValue(settings, settings.minHeight - 50.0f) == 0);
    CHECK(terrainHeightValue(settings, settings.maxHeight + 50.0f) == kMaxTerrainHeightValue);
    const float step = (settings.maxHeight - settings.minHeight) / static_cast<float>(kMaxTerrainHeightValue);
    for (const float height : {-37.25f, 0.0f, 12.5f, 433.3f}) {
        CHECK(std::abs(terrainHeight(settings, terrainHeightValue(settings, height)) - height) <= step);
    }
}

TEST_CASE("Terrain: a new terrain is flat at the height, without holes, all in the first layer")
{
    const TerrainData data = makeTerrain(smallSettings(), 10.0f);
    const auto samples = static_cast<std::size_t>(terrainSamples(data.settings));
    REQUIRE(data.heights.size() == samples * samples);
    CHECK(terrainHeight(data.settings, data.heights[samples * 7 + 3]) == doctest::Approx(10.0f).epsilon(0.001));
    CHECK(std::ranges::count(data.holes, kTerrainHole) == 0);
    REQUIRE(data.weights.size() == 2);
    CHECK(std::ranges::all_of(data.weights[0], [](std::uint8_t weight) {
        return weight == kFullTerrainWeight;
    }));
    CHECK(std::ranges::all_of(data.weights[1], [](std::uint8_t weight) {
        return weight == 0;
    }));
}

TEST_CASE("Terrain: sizes that are not powers of two, an empty range or too many layers are refused")
{
    std::string error;
    CHECK(validTerrainSettings(smallSettings(), error));
    TerrainSettings settings = smallSettings();
    settings.resolution = 300;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = smallSettings();
    settings.resolution = kMaxTerrainResolution * 2;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = smallSettings();
    settings.weightResolution = 32;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = smallSettings();
    settings.maxHeight = settings.minHeight;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = smallSettings();
    settings.size = 0.0f;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = smallSettings();
    settings.layers.assign(kMaxTerrainLayers + 1, {kSand});
    CHECK_FALSE(validTerrainSettings(settings, error));
}

TEST_CASE("Terrain: a written terrain loads back with the same heights, weights, holes and layers")
{
    const TerrainData data = bumpyTerrain();
    std::string error;
    const auto loaded = roundTrip(data, error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->settings == data.settings);
    CHECK(loaded->heights == data.heights);
    CHECK(loaded->holes == data.holes);
    CHECK(loaded->weights == data.weights);
}

TEST_CASE("Terrain: a tile is the rows of its square, and the edge tiles are narrower")
{
    TerrainData data = bumpyTerrain();
    const auto maps = terrainMaps(std::as_const(data));
    // Высоты, дыры и два слоя весов.
    REQUIRE(maps.size() == 4);
    const TerrainMap<const std::uint8_t>& heights = maps[0];
    CHECK(terrainTileCount(heights.side) == 9);
    CHECK(terrainTileByteSize(heights.side, heights.valueBytes, 0) == kTerrainTile * kTerrainTile * 2);
    // Последняя плитка - один отсчёт в углу.
    CHECK(terrainTileByteSize(heights.side, heights.valueBytes, 8) == 2);
    const std::vector<std::uint8_t> corner = terrainTileBytes(heights, 8);
    std::uint16_t value = 0;
    std::memcpy(&value, corner.data(), sizeof(value));
    CHECK(value == data.heights.back());

    // Плитка, записанная на место, - та же карта.
    const std::vector<std::uint8_t> middle = terrainTileBytes(heights, 4);
    std::ranges::fill(data.heights, 0);
    setTerrainTileBytes(terrainMaps(data)[0], 4, middle);
    const int samples = terrainSamples(data.settings);
    CHECK(
        data.heights[static_cast<std::size_t>(kTerrainTile * samples + kTerrainTile)]
        == kTerrainTile * 97 + kTerrainTile * 31
    );
    CHECK(data.heights[0] == 0);
}

TEST_CASE("Terrain: changing one tile rewrites only it")
{
    TerrainData data = bumpyTerrain();
    TerrainFileWriter writer;
    const auto first = writer.bytes(data);
    REQUIRE(first);
    // Высоты и дыры по 9 плиток, веса по одной.
    CHECK(writer.compressedTiles() == 9 + 9 + 1 + 1);

    const auto same = writer.bytes(data);
    REQUIRE(same);
    CHECK(writer.compressedTiles() == 0);
    CHECK(*same == *first);

    // Отсчёт посередине - в средней плитке высот.
    const int samples = terrainSamples(data.settings);
    data.heights[static_cast<std::size_t>(samples * samples / 2)] += 1;
    const auto changed = writer.bytes(data);
    REQUIRE(changed);
    CHECK(writer.compressedTiles() == 1);
    std::string error;
    const auto loaded = terrainFromBytes(*changed, error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->heights == data.heights);
}

TEST_CASE("Terrain: a file of an unknown version, a broken or a cut file is refused")
{
    ByteWriter newer;
    for (const char c : kTerrainFileMagic) {
        newer.write(c);
    }
    nlohmann::json header = terrainHeaderToJson(smallSettings());
    header["version"] = FileFormat::versionOf(header) + 1;
    newer.writeJson(header);
    std::string error;
    CHECK_FALSE(terrainFromBytes(newer.bytes(), error));
    CHECK(error.find("version") != std::string::npos);

    TerrainFileWriter writer;
    const auto bytes = writer.bytes(bumpyTerrain());
    REQUIRE(bytes);
    const std::span<const std::uint8_t> whole(*bytes);
    CHECK_FALSE(terrainFromBytes(whole.first(whole.size() / 2), error));
    CHECK_FALSE(terrainFromBytes(whole.first(kTerrainFileMagic.size()), error));
    std::vector<std::uint8_t> broken = *bytes;
    broken[broken.size() - 3] ^= 0xFF;
    CHECK_FALSE(terrainFromBytes(broken, error));
    const std::string text = "not a terrain";
    CHECK_FALSE(terrainFromBytes({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}, error));

    TerrainData wrong = bumpyTerrain();
    wrong.settings.resolution = 300;
    CHECK_FALSE(writer.bytes(wrong));
}

TEST_CASE("Terrain: a 16-bit PNG and a RAW height map give back the same heights")
{
    HeightImage image{5, 3, {}};
    for (int i = 0; i < image.width * image.height; ++i) {
        image.values.push_back(static_cast<std::uint16_t>(i * 4099));
    }
    image.values.front() = 0;
    image.values.back() = kMaxTerrainHeightValue;
    std::string error;
    const auto png = heightImageFromBytes(heightImageBytes(image, kHeightImagePngExtension), ".PNG", error);
    REQUIRE_MESSAGE(png, error);
    CHECK(*png == image);

    HeightImage square{3, 3, {0, 1, 2, 300, 400, 500, 65535, 65534, 7}};
    const auto raw = heightImageFromBytes(heightImageBytes(square, kHeightImageR16Extension), ".raw", error);
    REQUIRE_MESSAGE(raw, error);
    CHECK(*raw == square);

    // RAW не квадрат - сторону не узнать.
    const std::vector<std::uint8_t> odd(2 * 6, 0);
    CHECK_FALSE(heightImageFromBytes(odd, ".raw", error));
    CHECK(heightImageBytes(image, ".jpg").empty());
    CHECK_FALSE(heightImageFromBytes(odd, ".jpg", error));
}

TEST_CASE("TerrainLayer: a layer goes through its file, and a tiling too small is raised")
{
    TerrainLayerData layer;
    layer.albedo = {21};
    layer.normal = {22};
    layer.mask = {23};
    layer.tiling = 3.5f;
    layer.triplanar = true;
    layer.physicsMaterial = {24};
    std::string error;
    const auto loaded = terrainLayerFromJson(terrainLayerToJson(layer), error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(*loaded == layer);

    nlohmann::json tiny = terrainLayerToJson(layer);
    tiny["tiling"] = 0.0f;
    const auto raised = terrainLayerFromJson(tiny, error);
    REQUIRE(raised);
    CHECK(raised->tiling == kMinTerrainLayerTiling);

    nlohmann::json newer = terrainLayerToJson(layer);
    newer["version"] = FileFormat::versionOf(newer) + 1;
    CHECK_FALSE(terrainLayerFromJson(newer, error));
}
