#include "RecordingDevice.hpp"
#include "TestFrames.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/FileFormat.hpp>
#include <yqlora/import/HeightImage.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/math/Math.hpp>
#include <yqlora/math/Triangle.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ByteStream.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>
#include <yqlora/terrain/TerrainLod.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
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

namespace {

// Пирамида без границ: видно всё.
Frustum everything()
{
    constexpr float kFar = 1.0e9f;
    Frustum frustum;
    frustum.planes = {
        Vec4(1, 0, 0, kFar),
        Vec4(-1, 0, 0, kFar),
        Vec4(0, 1, 0, kFar),
        Vec4(0, -1, 0, kFar),
        Vec4(0, 0, 1, kFar),
        Vec4(0, 0, -1, kFar),
    };

    return frustum;
}

// Отрезки сторон двух квадратов совпадают хотя бы частью: квадраты соседи.
bool touching(const TerrainInstance& a, const TerrainInstance& b)
{
    const float eps = 1.0e-3f;
    const auto overlap = [&](float a0, float a1, float b0, float b1) {
        return std::min(a1, b1) - std::max(a0, b0) > eps;
    };
    const bool sideX = std::abs(a.origin.x + a.size - b.origin.x) < eps
                       || std::abs(b.origin.x + b.size - a.origin.x) < eps;
    const bool sideZ = std::abs(a.origin.y + a.size - b.origin.y) < eps
                       || std::abs(b.origin.y + b.size - a.origin.y) < eps;

    return (sideX && overlap(a.origin.y, a.origin.y + a.size, b.origin.y, b.origin.y + b.size))
           || (sideZ && overlap(a.origin.x, a.origin.x + a.size, b.origin.x, b.origin.x + b.size));
}

// Холмистый ландшафт 4 км: высоты от 0 до 300 м волнами.
TerrainData hills(int resolution, float size)
{
    TerrainSettings settings;
    settings.size = size;
    settings.resolution = resolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    TerrainData data = makeTerrain(settings);
    const int samples = terrainSamples(settings);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float height = 150.0f
                                 + 150.0f * std::sin(static_cast<float>(x) * 0.01f)
                                       * std::cos(static_cast<float>(z) * 0.013f);
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(settings, height);
        }
    }

    return data;
}

} // namespace

TEST_CASE("TerrainLod: the height tree keeps the lowest and highest height of every node")
{
    const TerrainData data = hills(kMinTerrainResolution, 256.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    // 256 клеток - 8 листов по 32 на сторону: уровни 8, 4, 2, 1 узла.
    CHECK(tree.levels == 4);
    CHECK(tree.nodesPerSide(0) == 8);
    CHECK(tree.nodeSize(tree.levels - 1) == doctest::Approx(256.0f));
    const auto lowest = *std::ranges::min_element(data.heights);
    const auto highest = *std::ranges::max_element(data.heights);
    const Bounds bounds = terrainLocalBounds(tree);
    CHECK(bounds.min.y == doctest::Approx(terrainHeight(data.settings, lowest)));
    CHECK(bounds.max.y == doctest::Approx(terrainHeight(data.settings, highest)));
    CHECK(bounds.max.x == doctest::Approx(256.0f));
}

TEST_CASE("TerrainLod: the picked quadrants tile the terrain and neighbours are within one level")
{
    const TerrainData data = hills(1024, 2048.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    const std::vector<float> ranges = terrainLodRanges(tree, 50.0f, kDefaultTerrainLodError, {});
    for (const Vec3 camera :
         {Vec3(0.0f, 10.0f, 0.0f),
          Vec3(1000.0f, 200.0f, 700.0f),
          Vec3(1500.0f, 400.0f, 2047.0f),
          Vec3(-300.0f, 50.0f, 900.0f),
          Vec3(1024.0f, 2000.0f, 1024.0f)}) {
        CAPTURE(camera);
        std::vector<TerrainInstance> instances;
        selectTerrainInstances(tree, ranges, camera, everything(), Mat4(1.0f), instances);
        REQUIRE_FALSE(instances.empty());
        float area = 0.0f;
        for (const TerrainInstance& each : instances) {
            area += each.size * each.size;
        }
        CHECK(area == doctest::Approx(2048.0f * 2048.0f));
        for (std::size_t i = 0; i < instances.size(); ++i) {
            for (std::size_t j = i + 1; j < instances.size(); ++j) {
                if (touching(instances[i], instances[j])) {
                    CHECK(std::abs(instances[i].level - instances[j].level) <= 1.0f);
                }
            }
        }
    }
}

TEST_CASE("TerrainLod: a terrain out of the frustum draws nothing, and moving it out by its matrix too")
{
    const TerrainData data = hills(kMinTerrainResolution, 256.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    const std::vector<float> ranges = terrainLodRanges(tree, 20.0f, kDefaultTerrainLodError, {});
    Frustum onlyFar = everything();
    // Видно только x >= 1000.
    onlyFar.planes[0] = Vec4(1, 0, 0, -1000.0f);
    std::vector<TerrainInstance> instances;
    selectTerrainInstances(tree, ranges, Vec3(10.0f), onlyFar, Mat4(1.0f), instances);
    CHECK(instances.empty());
    selectTerrainInstances(
        tree,
        ranges,
        Vec3(10.0f),
        onlyFar,
        glm::translate(Mat4(1.0f), Vec3(900.0f, 0, 0)),
        instances
    );
    CHECK_FALSE(instances.empty());
    for (const TerrainInstance& each : instances) {
        CHECK(each.origin.x + each.size + 900.0f >= 1000.0f);
    }
}

TEST_CASE("TerrainLod: a 4 km terrain draws a bounded number of quadrants wherever the camera is")
{
    const TerrainData data = hills(kMaxTerrainResolution, 4096.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    CHECK(tree.levels == 8);
    const std::vector<float> ranges = terrainLodRanges(tree, 32.0f, kDefaultTerrainLodError, {});
    // Каждый уровень даёт кольцо четвертей вокруг камеры: их число от
    // размера ландшафта не зависит.
    constexpr std::size_t kBound = 512;
    const int samples = terrainSamples(data.settings);
    for (const Vec2 point : {Vec2(2048.0f, 2048.0f), Vec2(5.0f, 5.0f), Vec2(4000.0f, 100.0f)}) {
        // Камера в двух метрах над землёй (отсчёт через метр).
        const auto sample = static_cast<std::size_t>(static_cast<int>(point.y) * samples + static_cast<int>(point.x));
        const Vec3 camera(point.x, terrainHeight(data.settings, data.heights[sample]) + 2.0f, point.y);
        CAPTURE(camera);
        std::vector<TerrainInstance> instances;
        selectTerrainInstances(tree, ranges, camera, everything(), Mat4(1.0f), instances);
        CHECK(instances.size() <= kBound);
        // Под камерой - самый мелкий уровень.
        const auto under = std::ranges::find_if(instances, [&](const TerrainInstance& each) {
            return camera.x >= each.origin.x && camera.x <= each.origin.x + each.size && camera.z >= each.origin.y
                   && camera.z <= each.origin.y + each.size;
        });
        REQUIRE(under != instances.end());
        CHECK(under->level == 0.0f);
    }
}

TEST_CASE("TerrainLod: ranges double from the nearest one, and vertices start to meet the coarser grid before the end")
{
    const TerrainHeightTree tree = buildTerrainHeightTree(hills(1024, 1024.0f));
    const std::vector<float> ranges = terrainLodRanges(tree, 64.0f, kDefaultTerrainLodError, {});
    REQUIRE(ranges.size() == static_cast<std::size_t>(tree.levels));
    CHECK(ranges[0] == doctest::Approx(64.0f));
    CHECK(ranges[1] == doctest::Approx(128.0f));
    // Ближняя дальность не меньше двух листов (лист - 32 м).
    CHECK(terrainLodRanges(tree, 1.0f, kDefaultTerrainLodError, {})[0] == doctest::Approx(64.0f));
    const std::vector<Vec2> morphs = terrainMorphRanges(ranges);
    CHECK(morphs[0].y == doctest::Approx(64.0f));
    CHECK(morphs[1].x > ranges[0]);
    CHECK(morphs[1].x < ranges[1]);
}

namespace {

// Горы: острые гребни двух размеров (склоны до 60 градусов) и каменистая
// мелочь по отсчётам, от 20 до 165 м.
TerrainData mountains(int resolution, float size)
{
    TerrainSettings settings;
    settings.size = size;
    settings.resolution = resolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.maxHeight = 200.0f;
    TerrainData data = makeTerrain(settings);
    const int samples = terrainSamples(settings);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float fx = static_cast<float>(x) * size / static_cast<float>(resolution);
            const float fz = static_cast<float>(z) * size / static_cast<float>(resolution);
            const float ridges = std::abs(std::sin(fx * 0.012f + std::cos(fz * 0.009f) * 2.0f))
                                 + 0.3f * std::abs(std::sin(fz * 0.05f - fx * 0.035f));
            const auto hash = static_cast<std::uint32_t>(x * 73856093) ^ static_cast<std::uint32_t>(z * 19349663);
            const float stones = static_cast<float>(hash % 1000u) / 1000.0f;
            const float height = 20.0f + 110.0f * ridges + 0.2f * stones;
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(settings, height);
        }
    }

    return data;
}

// Высота сетки шага step отсчётов в отсчёте (sx, sz) по плоскости её
// треугольника (диагональ клетки из (x, z) в (x + 1, z + 1)).
float gridHeight(const TerrainData& data, int step, int sx, int sz)
{
    const int samples = terrainSamples(data.settings);
    const auto height = [&](int x, int z) {
        return terrainHeight(data.settings, data.heights[static_cast<std::size_t>(z * samples + x)]);
    };
    const int x0 = std::min(sx / step, (samples - 1) / step - 1) * step;
    const int z0 = std::min(sz / step, (samples - 1) / step - 1) * step;
    const Vec3 a(0.0f, height(x0, z0), 0.0f);
    const Vec3 c(1.0f, height(x0 + step, z0 + step), 1.0f);
    const float u = static_cast<float>(sx - x0) / static_cast<float>(step);
    const float v = static_cast<float>(sz - z0) / static_cast<float>(step);
    const Vec3 b = u >= v ? Vec3(1.0f, height(x0 + step, z0), 0.0f) : Vec3(0.0f, height(x0, z0 + step), 1.0f);
    const Vec3 normal = glm::cross(b - a, c - a);

    return a.y - (normal.x * u + normal.z * v) / normal.y;
}

// Четвертей у узла по стороне.
constexpr int kQuadrantsPerNode = 2;

// На сколько пикселей в виде высотой screenHeight с проекцией projection
// видна ошибка формы error на расстоянии distance.
float errorPixels(float error, float distance, const Mat4& projection, float screenHeight)
{
    return error * projection[1][1] * screenHeight * 0.5f / distance;
}

} // namespace

TEST_CASE(
    "TerrainLod: the shape error of a level is not less than the real distance, and not more than the vertical one"
)
{
    const TerrainData data = mountains(kMinTerrainResolution, 256.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    const int samples = terrainSamples(data.settings);
    const int cells = data.settings.resolution;
    const auto point = [&](int x, int z) {
        return Vec3(
            static_cast<float>(x) * tree.cellSize,
            terrainHeight(data.settings, data.heights[static_cast<std::size_t>(z * samples + x)]),
            static_cast<float>(z) * tree.cellSize
        );
    };
    CHECK(tree.levelErrors[0] == 0.0f);
    for (int level = 1; level < tree.levels; ++level) {
        CAPTURE(level);
        const int step = 1 << level;
        float vertical = 0.0f;
        float real = 0.0f;
        for (int z = 0; z < samples; ++z) {
            for (int x = 0; x < samples; ++x) {
                vertical = std::max(vertical, std::abs(gridHeight(data, step, x, z) - gridHeight(data, 1, x, z)));
                // До сетки уровня - ближайший из треугольников клеток вокруг.
                const Vec3 sample = point(x, z);
                float nearest = std::numeric_limits<float>::max();
                for (int cz = std::max(z / step - 1, 0); cz <= std::min(z / step + 1, cells / step - 1); ++cz) {
                    for (int cx = std::max(x / step - 1, 0); cx <= std::min(x / step + 1, cells / step - 1); ++cx) {
                        const Vec3 corner = point(cx * step, cz * step);
                        const Vec3 diagonal = point(cx * step + step, cz * step + step);
                        for (const Vec3& side :
                             {point(cx * step + step, cz * step), point(cx * step, cz * step + step)}) {
                            nearest = std::min(
                                nearest,
                                glm::distance(sample, closestPointOnTriangle(sample, corner, side, diagonal))
                            );
                        }
                    }
                }
                real = std::max(real, nearest);
            }
        }
        const float estimate = tree.levelErrors[static_cast<std::size_t>(level)];
        CHECK(estimate >= real - 0.001f);
        if (level == 1) {
            CHECK(estimate <= vertical + 0.001f);
        }
    }
}

TEST_CASE("TerrainLod: a cliff costs its sideways shift, not its height")
{
    TerrainSettings settings;
    settings.size = 256.0f;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    TerrainData data = makeTerrain(settings);
    const int samples = terrainSamples(settings);
    // Отвесная стенка в 50 м между отсчётами 100 и 101 по x.
    for (int z = 0; z < samples; ++z) {
        for (int x = 101; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(settings, 50.0f);
        }
    }
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    // Грубая сетка уровня 1 ставит стенку наклонно на две клетки: полная
    // сетка отходит от неё не больше чем на клетку, а не на 25 м.
    CHECK(tree.levelErrors[1] <= 2.0f * tree.cellSize);
    CHECK(tree.levelErrors[1] > 0.0f);
}

TEST_CASE("TerrainLod: far away the mountains keep their shape within the tolerance, with fewer triangles")
{
    // Как в витрине: 448 м, 1024 клетки - на клетку меньше полуметра.
    const TerrainData data = mountains(1024, 448.0f);
    const TerrainHeightTree tree = buildTerrainHeightTree(data);
    constexpr float kScreenHeight = 1080.0f;
    const TerrainLodView lens{
        .projection = math::perspective(glm::radians(60.0f), 16.0f / 9.0f, 0.1f, 5000.0f),
        .screenHeight = kScreenHeight,
    };
    for (const float tolerance : {kDefaultTerrainLodError, 4.0f}) {
        CAPTURE(tolerance);
        for (const Vec3 camera :
             {Vec3(5.0f, 140.0f, 5.0f),
              Vec3(224.0f, 160.0f, 224.0f),
              Vec3(440.0f, 250.0f, 100.0f),
              Vec3(-300.0f, 150.0f, 200.0f),
              Vec3(224.0f, 1500.0f, -2000.0f)}) {
            CAPTURE(camera);
            TerrainLodView view = lens;
            view.camera = camera;
            const std::vector<float> ranges = terrainLodRanges(tree, kDefaultTerrainLodDistance, tolerance, view);
            const std::vector<Vec2> morphs = terrainMorphRanges(ranges);
            std::vector<TerrainInstance> instances;
            selectTerrainInstances(tree, ranges, camera, everything(), Mat4(1.0f), instances);
            REQUIRE_FALSE(instances.empty());
            std::size_t quads = 0;
            for (const TerrainInstance& each : instances) {
                quads += static_cast<std::size_t>(kTerrainQuadrantGrid * kTerrainQuadrantGrid);
                const auto level = static_cast<int>(each.level);
                if (level == 0) {
                    continue;
                }
                // Коробка четверти - коробка ребёнка узла по дереву высот.
                const float child = tree.nodeSize(level - 1);
                const auto cx = static_cast<int>(std::round(each.origin.x / child));
                const auto cz = static_cast<int>(std::round(each.origin.y / child));
                const Vec2 heights = tree.ranges[static_cast<std::size_t>(level - 1)]
                                                [static_cast<std::size_t>(cz * tree.nodesPerSide(level - 1) + cx)];
                const Vec3 nearest = glm::clamp(
                    camera,
                    Vec3(each.origin.x, heights.x, each.origin.y),
                    Vec3(each.origin.x + each.size, heights.y, each.origin.y + each.size)
                );
                const float distance = glm::distance(camera, nearest);
                // Ошибка уровня в этой четверти - её узла в дереве.
                const float error = tree.errors[static_cast<std::size_t>(level)][static_cast<std::size_t>(
                    (cz / kQuadrantsPerNode) * tree.nodesPerSide(level) + cx / kQuadrantsPerNode
                )];
                CHECK(errorPixels(error, distance, lens.projection, kScreenHeight) <= tolerance * 1.001f);
                // Вершины, что уже сходятся к сетке уровня выше, - с ошибкой
                // её узла.
                const Vec3 low(each.origin.x, heights.x, each.origin.y);
                const Vec3 high(each.origin.x + each.size, heights.y, each.origin.y + each.size);
                const float farthest = glm::length(glm::max(glm::abs(camera - low), glm::abs(camera - high)));
                if (level + 1 < tree.levels && farthest >= morphs[static_cast<std::size_t>(level)].x) {
                    const int parentSide = tree.nodesPerSide(level + 1);
                    const float parentError = tree.errors[static_cast<std::size_t>(level + 1)][static_cast<std::size_t>(
                        (cz / (kQuadrantsPerNode * 2)) * parentSide + cx / (kQuadrantsPerNode * 2)
                    )];
                    CHECK(
                        errorPixels(
                            parentError,
                            std::max(distance, morphs[static_cast<std::size_t>(level)].x),
                            lens.projection,
                            kScreenHeight
                        )
                        <= tolerance * 1.001f
                    );
                }
            }
            // За 2 км сетка грубее полной: треугольников меньше.
            if (camera.z < 0.0f) {
                CHECK(quads <= static_cast<std::size_t>(1024 * 1024 / 4));
            }
        }
    }
}

TEST_CASE("TerrainLod: an orthographic view keeps the finest level while the coarse error shows")
{
    const TerrainHeightTree tree = buildTerrainHeightTree(mountains(kMinTerrainResolution, 256.0f));
    // 10 м на всю высоту экрана: ошибка уровня 1 видна на десятки пикселей,
    // и весь ландшафт остаётся самым мелким уровнем.
    const TerrainLodView close{
        .camera = Vec3(128.0f, 300.0f, 128.0f),
        .projection = glm::orthoRH_ZO(-5.0f, 5.0f, -5.0f, 5.0f, 0.1f, 500.0f),
        .screenHeight = 1080.0f,
    };
    const std::vector<float>
        ranges = terrainLodRanges(tree, kDefaultTerrainLodDistance, kDefaultTerrainLodError, close);
    std::vector<TerrainInstance> instances;
    selectTerrainInstances(tree, ranges, close.camera, everything(), Mat4(1.0f), instances);
    REQUIRE_FALSE(instances.empty());
    for (const TerrainInstance& each : instances) {
        CHECK(each.level == 0.0f);
    }
    // Весь ландшафт на десяти пикселях: ошибка не видна, дальности обычные.
    TerrainLodView far = close;
    far.projection = glm::orthoRH_ZO(-1e5f, 1e5f, -1e5f, 1e5f, 0.1f, 500.0f);
    far.screenHeight = 10.0f;
    CHECK(terrainLodRanges(tree, 64.0f, kDefaultTerrainLodError, far)[0] == doctest::Approx(64.0f));
}

namespace {

// Кадр с плоским ландшафтом 64 м под камерой на высоте 20 м, смотрящей
// вниз, и солнцем с тенями; ландшафт - на слое layer.
struct TerrainFrame {
    TerrainData data = makeTerrain(smallSettings());
    test::TestMaterials materials;
    FrameData frame;

    explicit TerrainFrame(int layer = 0)
    {
        const Vec3 eye(32.0f, 20.0f, 32.0f);
        frame.views.push_back({
            .camera =
                {
                    .view = glm::lookAt(eye, Vec3(32.0f, 0.0f, 32.0f), Vec3(0.0f, 0.0f, -1.0f)),
                    .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 200.0f),
                    .position = eye,
                },
            .mask = LayerMask{1} << 0,
        });
        frame.lights.push_back({
            .kind = LightKind::Directional,
            .direction = glm::normalize(Vec3(-1.0f, -1.0f, 0.0f)),
            .color = Vec3(1.0f),
            .sun = true,
            .shadows = ShadowMode::Hard,
        });
        frame.terrains.push_back({
            .data = &data,
            .id = builtin::kFirstProjectId + 1,
            .revision = 1,
            .material = materials.addWithShader(frame, builtin::kTerrainShader),
            .layers = {FrameTerrainLayer{}, FrameTerrainLayer{}},
            .lodDistance = kDefaultTerrainLodDistance,
            .lodError = kDefaultTerrainLodError,
            .layer = layer,
        });
    }
};

std::vector<test::Command> terrainDraws(const test::RecordingDevice& device)
{
    std::vector<test::Command> draws;
    std::string shader;
    for (const test::Command& command : device.recorded) {
        if (command.kind == test::CommandKind::BindPipeline) {
            shader = command.shader;
        }
        if (command.kind == test::CommandKind::DrawIndexedInstanced && shader == "Terrain") {
            draws.push_back(command);
        }
    }

    return draws;
}

} // namespace

TEST_CASE("Terrain rendering: one instanced draw per pass, shadows only from casters, the view mask is kept")
{
    auto owned = std::make_unique<test::RecordingDevice>();
    test::RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    const auto draws = [&](TerrainFrame& scene) {
        device.recorded.clear();
        renderer.render(scene.frame);
        renderer.present();

        return terrainDraws(device);
    };

    TerrainFrame scene;
    const std::vector<test::Command> all = draws(scene);
    // Предпроход и основной проход вида плюс каскады теней солнца.
    REQUIRE(all.size() > 2);
    for (const test::Command& draw : all) {
        CHECK(draw.value == all.front().value);
        CHECK(draw.instances > 0);
    }

    // Без теней остаются проходы вида: одни и те же четверти по камере.
    scene.frame.terrains.front().castShadows = false;
    const std::vector<test::Command> viewOnly = draws(scene);
    REQUIRE(viewOnly.size() == 2);
    CHECK(viewOnly[0].instances == viewOnly[1].instances);
    CHECK(viewOnly.size() < all.size());

    // Слой, которого вид не рисует, - ландшафта нет вовсе.
    TerrainFrame hidden(1);
    hidden.frame.terrains.front().castShadows = false;
    CHECK(draws(hidden).empty());
}
