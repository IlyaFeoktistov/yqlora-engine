#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainSystem.hpp>

#include <yqlora/core/WorkerPool.hpp>
#include <yqlora/editor/TerrainEditing.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainDetails.hpp>
#include <yqlora/terrain/TerrainEditing.hpp>
#include <yqlora/terrain/TerrainSurface.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr ResourceId kGrassMesh = 21;
constexpr ResourceId kGrassMaterial = 22;
constexpr ResourceId kFlowerMesh = 23;
constexpr float kDensity = 8.0f;

// Ландшафт 256 x 256 м с наклоном по X и двумя видами мелочи: трава
// всюду, цветы - нигде.
TerrainData meadow()
{
    TerrainSettings settings;
    settings.size = 256.0f;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.detailResolution = kMinTerrainDetailResolution;
    settings.minHeight = -10.0f;
    settings.maxHeight = 90.0f;
    settings.details = {
        {.mesh = {kGrassMesh}, .material = {kGrassMaterial}, .density = kDensity, .fadeEnd = 20.0f},
        {.mesh = {kFlowerMesh}, .material = {kGrassMaterial}, .density = kDensity, .fadeEnd = 20.0f},
    };
    TerrainData data = makeTerrain(settings);
    const int samples = terrainSamples(settings);
    const float step = settings.size / static_cast<float>(settings.resolution);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(
                settings,
                0.1f * static_cast<float>(x) * step
            );
        }
    }
    std::ranges::fill(data.densities[0], kFullTerrainDensity);

    return data;
}

std::vector<MeshInstance> cell(const TerrainData& data, const DetailCellKey& key)
{
    const std::optional<DetailCellInput> input = detailCellInput(data, key);
    REQUIRE(input);

    return fillDetailCell(*input);
}

Vec3 positionOf(const MeshInstance& instance)
{
    return {instance.rows[0].w, instance.rows[1].w, instance.rows[2].w};
}

} // namespace

TEST_CASE("Terrain details: kinds and densities go through the file and back, a file without them has none")
{
    TerrainData data = meadow();
    data.densities[1][5] = 77;
    TerrainFileWriter writer;
    std::string error;
    auto loaded = terrainFromBytes(*writer.bytes(data), error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->settings == data.settings);
    CHECK(loaded->densities == data.densities);

    data.settings.details.clear();
    data.densities.clear();
    loaded = terrainFromBytes(*writer.bytes(data), error);
    REQUIRE_MESSAGE(loaded, error);
    CHECK(loaded->settings.details.empty());
    CHECK(loaded->densities.empty());

    // Плохая сторона карты плотности и слишком много видов не годятся.
    TerrainSettings settings = meadow().settings;
    settings.detailResolution = 100;
    CHECK_FALSE(validTerrainSettings(settings, error));
    settings = meadow().settings;
    settings.details.resize(kMaxTerrainDetails + 1);
    CHECK_FALSE(validTerrainSettings(settings, error));
}

TEST_CASE("Terrain details: a cell gives the same instances every time, as many as its density, on the ground")
{
    const TerrainData data = meadow();
    const DetailCellKey key{.kind = 0, .x = 3, .z = 5};
    const std::vector<MeshInstance> first = cell(data, key);
    const std::vector<MeshInstance> second = cell(data, key);
    REQUIRE(first.size() == second.size());
    CHECK(std::ranges::equal(first, second, [](const MeshInstance& a, const MeshInstance& b) {
        return a.rows[0] == b.rows[0] && a.rows[1] == b.rows[1] && a.rows[2] == b.rows[2] && a.tint == b.tint;
    }));
    const float expected = kDensity * kDetailCell * kDetailCell;
    CHECK(static_cast<float>(first.size()) == doctest::Approx(expected).epsilon(0.02));

    // Каждый экземпляр в своей ячейке и стоит на земле.
    for (const MeshInstance& instance : first) {
        const Vec3 at = positionOf(instance);
        CHECK(at.x >= 3.0f * kDetailCell);
        CHECK(at.x <= 4.0f * kDetailCell);
        CHECK(at.z >= 5.0f * kDetailCell);
        CHECK(at.z <= 6.0f * kDetailCell);
        const auto ground = terrainSurfaceAt(data, Vec2(at.x, at.z));
        REQUIRE(ground);
        CHECK(at.y == doctest::Approx(ground->height).epsilon(0.001));
    }

    // Соседняя ячейка - другая мелочь, вид без плотности - никакой.
    CHECK_FALSE(positionOf(cell(data, {.kind = 0, .x = 4, .z = 5}).front()) == positionOf(first.front()));
    CHECK(cell(data, {.kind = 1, .x = 3, .z = 5}).empty());
}

TEST_CASE("Terrain details: half the density keeps about half, and none grows in a hole")
{
    TerrainData data = meadow();
    std::ranges::fill(data.densities[0], kFullTerrainDensity / 2);
    // Среднее по 16 ячейкам: разброс одной ячейки сглаживается.
    std::size_t total = 0;
    for (int x = 0; x < 4; ++x) {
        for (int z = 0; z < 4; ++z) {
            total += cell(data, {.kind = 0, .x = x, .z = z}).size();
        }
    }
    const float expected = 0.5f * kDensity * kDetailCell * kDetailCell * 16.0f;
    CHECK(static_cast<float>(total) == doctest::Approx(expected).epsilon(0.1));

    // Дыра под всей ячейкой (1, 1).
    const int samples = terrainSamples(data.settings);
    const float step = data.settings.size / static_cast<float>(data.settings.resolution);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float px = static_cast<float>(x) * step;
            const float pz = static_cast<float>(z) * step;
            if (px >= kDetailCell - step && px <= 2.0f * kDetailCell + step && pz >= kDetailCell - step
                && pz <= 2.0f * kDetailCell + step) {
                data.holes[static_cast<std::size_t>(z * samples + x)] = kTerrainHole;
            }
        }
    }
    CHECK(cell(data, {.kind = 0, .x = 1, .z = 1}).empty());
}

TEST_CASE("Terrain details: the cells follow the camera, the far ones are freed, an edit rebuilds its cells")
{
    TerrainData data = meadow();
    WorkerPool workers(1);
    TerrainDetailCells cells;
    // Камера в (40, 40): ячейки вида с краем исчезания 20 м.
    cells.update(data, 1, nullptr, Vec3(40.0f, 5.0f, 40.0f), workers);
    cells.finish();
    REQUIRE_FALSE(cells.cells().empty());
    const auto near = [](const DetailCellKey& key, const Vec2& eye, float reach) {
        const Vec2 from = Vec2(static_cast<float>(key.x), static_cast<float>(key.z)) * kDetailCell;
        return glm::length(glm::clamp(eye, from, from + kDetailCell) - eye) <= reach;
    };
    for (const auto& [key, each] : cells.cells()) {
        // Цветов нет нигде: их ячейки пустые.
        CHECK((key.kind == 0) != each.instances.empty());
        CHECK(near(key, Vec2(40.0f), 20.0f));
    }
    const std::size_t count = cells.cells().size();

    // Камера ушла на 152 м: старых ячеек нет, новые - вокруг неё.
    cells.update(data, 1, nullptr, Vec3(192.0f, 5.0f, 192.0f), workers);
    cells.finish();
    CHECK(cells.cells().size() == count);
    for (const auto& [key, each] : cells.cells()) {
        CHECK(near(key, Vec2(192.0f), 20.0f));
    }
    CHECK(cells.pending() == 0);

    // Плотность обнулена под одной ячейкой: она пустеет, соседняя та же.
    const DetailCellKey edited{.kind = 0, .x = 23, .z = 23};
    const DetailCellKey other{.kind = 0, .x = 22, .z = 23};
    REQUIRE(cells.cells().contains(edited));
    REQUIRE(cells.cells().contains(other));
    const std::uint64_t otherRevision = cells.cells().at(other).revision;
    const float texel = data.settings.size / static_cast<float>(data.settings.detailResolution);
    const int perCell = static_cast<int>(kDetailCell / texel);
    const TerrainRegion region{.x = 23 * perCell, .z = 23 * perCell, .width = perCell, .height = perCell};
    REQUIRE(setTerrainDetailDensity(data, 0, region, std::vector<float>(perCell * perCell, 0.0f)));
    TerrainEditLog log;
    log.add(TerrainMapKind::Details, region);
    cells.update(data, 1, &log, Vec3(192.0f, 5.0f, 192.0f), workers);
    cells.finish();
    CHECK(cells.cells().at(edited).instances.empty());
    CHECK(cells.cells().at(other).revision == otherRevision);
}

TEST_CASE("Terrain details: changed kinds keep the density maps of the same mesh, a new kind starts empty")
{
    const TerrainData old = [] {
        TerrainData data = meadow();
        data.densities[1][3] = 99;
        return data;
    }();
    TerrainData data = old;
    // Трава убрана, цветы остались первыми, добавлен новый вид.
    data.settings.details.erase(data.settings.details.begin());
    data.settings.details.push_back({.mesh = {kGrassMesh + 100}});
    editor::resampleDensities(old, data);
    REQUIRE(data.densities.size() == 2);
    CHECK(data.densities[0] == old.densities[1]);
    CHECK(std::ranges::all_of(data.densities[1], [](std::uint8_t value) {
        return value == 0;
    }));
}

TEST_CASE("Terrain details: a scene draws the grass around the viewer as instanced items that fade, and code mows it")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    const std::filesystem::path directory = test::freshDirectory("terrain details");
    REQUIRE(Project::create(directory, "Game", registry));
    std::optional<Project> project(*Project::open(directory, registry));
    services.setProject(&*project);
    {
        TerrainData data = meadow();
        data.settings.details = {{.mesh = {builtin::kCubeMesh}, .material = {builtin::kDefaultMaterial}}};
        data.settings.details.front().fadeStart = 15.0f;
        data.settings.details.front().fadeEnd = 20.0f;
        data.densities.resize(1);
        TerrainFileWriter writer;
        REQUIRE(writer.write(directory / "Meadow.yterrain", data));
        const ResourceId file = project->resources().add("Meadow.yterrain");
        Scene scene{services};
        scene.createRoot<Node3D>("Root");
        auto& node = scene.root()->addChild<Node3D>("Ground");
        auto& terrain = node.addComponent<Terrain>();
        terrain.data = {file};
        scene.updateTransforms();

        const Vec3 eye(100.0f, 12.0f, 100.0f);
        const CameraData viewer{.position = eye};
        const auto grass = [&] {
            scene.system<TerrainSystem>()->finishDetails();
            const FrameData frame = extractFrame(scene, 1.0f, nullptr, viewer);
            std::size_t instances = 0;
            for (const DrawItem& item : frame.drawItems) {
                REQUIRE(item.instances);
                CHECK(item.fade == Vec2(15.0f, 20.0f));
                CHECK(item.node == node.id());
                instances += item.instances->size();
            }
            return instances;
        };
        // Первый кадр заказывает ячейки, следующий их рисует.
        extractFrame(scene, 1.0f, nullptr, viewer);
        const std::size_t full = grass();
        // Круг радиусом 20 м с полной плотностью.
        const float expected = kDensity * glm::pi<float>() * 20.0f * 20.0f;
        CHECK(static_cast<float>(full) > expected);

        // Скосили квадрат 16 x 16 м под зрителем: травы меньше на его площадь.
        const std::optional<TerrainRegion> mown = terrain.detailRegionAround(eye.x, eye.z, 8.0f);
        REQUIRE(mown);
        REQUIRE(terrain.setDetailDensity(
            0,
            *mown,
            std::vector<float>(static_cast<std::size_t>(mown->width * mown->height), 0.0f)
        ));
        extractFrame(scene, 1.0f, nullptr, viewer);
        const std::size_t after = grass();
        CHECK(static_cast<float>(full - after) == doctest::Approx(kDensity * 16.0f * 16.0f).epsilon(0.15));
    }
    services.setProject(nullptr);
}
