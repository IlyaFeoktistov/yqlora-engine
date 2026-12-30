#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/Snapping.hpp>
#include <yqlora/editor/TerrainBrushes.hpp>
#include <yqlora/editor/TerrainEditing.hpp>
#include <yqlora/editor/TerrainErosion.hpp>
#include <yqlora/editor/TerrainImages.hpp>
#include <yqlora/import/HeightImage.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainCollider.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>

#include <cmath>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

constexpr float kSize = 64.0f;
constexpr float kGround = 10.0f;

TerrainSettings smallSettings(std::vector<Ref<TerrainLayerData>> layers = {})
{
    TerrainSettings settings;
    settings.size = kSize;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.minHeight = 0.0f;
    settings.maxHeight = 100.0f;
    settings.layers = std::move(layers);

    return settings;
}

float heightOf(const TerrainData& data, int x, int z)
{
    return terrainHeight(data.settings, data.heights[static_cast<std::size_t>(z * terrainSamples(data.settings) + x)]);
}

// Отсчёт под точкой (метры) ландшафта smallSettings.
int sampleAt(float metres)
{
    return static_cast<int>(std::round(metres / kSize * static_cast<float>(kMinTerrainResolution)));
}

// Проект с ландшафтом ground.yterrain (два слоя, ровно на kGround) и
// сценой с узлом Ground: Terrain с ним и TerrainCollider; узел выбран.
struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("terrain_editing"), "Game", serializer, error);
        REQUIRE_MESSAGE(created, error);
        directory = created->directory();
        REQUIRE(writeTerrainLayerFile(directory / "grass.yterrainlayer", {}));
        REQUIRE(writeTerrainLayerFile(directory / "rock.yterrainlayer", {}));
        REQUIRE(session.open(*Project::open(directory, registry)));
        grass = session.project()->resources().id("grass.yterrainlayer");
        rock = session.project()->resources().id("rock.yterrainlayer");
        REQUIRE(
            TerrainFileWriter()
                .write(directory / "ground.yterrain", makeTerrain(smallSettings({{grass}, {rock}}), kGround))
        );
        ground = session.project()->resources().add("ground.yterrain");
        auto& node = session.scene().root()->addChild<Node3D>("Ground");
        terrain = &node.addComponent<Terrain>();
        terrain->data = {ground};
        node.addComponent<TerrainCollider>();
        session.scene().updateTransforms();
        session.selection().select(node.id());
    }

    TerrainEditing& editing()
    {
        return session.terrainEditing();
    }

    const TerrainData& cached()
    {
        const auto* data = session.resources().find<TerrainData>(ground);
        REQUIRE(data);

        return *data;
    }

    // Штрих в точке (x, z) метров длиной seconds, мазками по кадру 60 к/с.
    void stroke(float x, float z, float seconds)
    {
        const Vec3 at(x, kGround, z);
        REQUIRE(editing().beginStroke(at));
        constexpr float kFrame = 1.0f / 60.0f;
        for (float time = 0.0f; time < seconds - 1e-4f; time += kFrame) {
            editing().continueStroke(at, kFrame);
        }
        editing().endStroke();
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::filesystem::path directory;
    ResourceId grass = 0;
    ResourceId rock = 0;
    ResourceId ground = 0;
    Terrain* terrain = nullptr;
};

} // namespace

TEST_CASE("Terrain brush: full strength inside, a smooth falloff to nothing at the radius")
{
    const TerrainBrush brush{.radius = 10.0f, .strength = 1.0f, .falloff = 0.5f};
    CHECK(terrainBrushWeight(brush, 0.0f) == 1.0f);
    CHECK(terrainBrushWeight(brush, 5.0f) == 1.0f);
    CHECK(terrainBrushWeight(brush, 7.5f) == doctest::Approx(0.5f));
    CHECK(terrainBrushWeight(brush, 10.0f) == 0.0f);
    CHECK(terrainBrushWeight(brush, 12.0f) == 0.0f);
    float previous = 1.0f;
    for (float distance = 5.0f; distance <= 10.0f; distance += 0.25f) {
        const float weight = terrainBrushWeight(brush, distance);
        CHECK(weight <= previous);
        previous = weight;
    }
}

TEST_CASE("Terrain brush: the noise brush adds the noise in world axes times the strength, seamless between terrains")
{
    constexpr float kSeconds = 0.25f;
    constexpr float kStrength = 0.5f;
    const TerrainData data = makeTerrain(smallSettings(), kGround);
    const TerrainHeightField field = terrainHeightField(data);
    const auto noise = std::make_shared<const Noise>(
        NoiseSettings{.kind = NoiseKind::Perlin, .seed = 2, .frequency = 0.1f}
    );
    const Vec3 placed(100.0f, 0.0f, -40.0f);
    const TerrainBrush brush{
        .radius = 8.0f,
        .strength = kStrength,
        .falloff = 0.5f,
        .noise = noise,
        .toWorld = glm::translate(Mat4(1.0f), placed),
    };
    const Vec2 center(32.0f, 32.0f);
    const auto edit = sculptTerrain(field, TerrainTool::Noise, brush, center, kSeconds);
    REQUIRE(edit);
    int fullStrength = 0;
    int changed = 0;
    for (int z = 0; z < edit->region.height; ++z) {
        for (int x = 0; x < edit->region.width; ++x) {
            const Vec2 local = Vec2(static_cast<float>(edit->region.x + x), static_cast<float>(edit->region.z + z))
                               * field.step;
            const float height = edit->heights[static_cast<std::size_t>(z * edit->region.width + x)];
            const float before = field.at(edit->region.x + x, edit->region.z + z);
            changed += std::abs(height - before) > 1e-4f ? 1 : 0;
            if (terrainBrushWeight(brush, local - center) < 1.0f) {
                continue;
            }
            ++fullStrength;
            const float expected = before
                                   + kStrength * noise->sample(local.x + placed.x, local.y + placed.z)
                                         * kTerrainRaiseRate * kSeconds;
            CHECK(height == doctest::Approx(expected).epsilon(1e-4));
        }
    }
    CHECK(fullStrength > 0);
    CHECK(changed > fullStrength / 2);

    // Ландшафт справа вплотную: точка общего края поднимается одинаково.
    TerrainBrush right = brush;
    right.toWorld = glm::translate(Mat4(1.0f), placed + Vec3(kSize, 0.0f, 0.0f));
    const auto leftEdge = sculptTerrain(field, TerrainTool::Noise, brush, {kSize, 32.0f}, kSeconds);
    const auto rightEdge = sculptTerrain(field, TerrainTool::Noise, right, {0.0f, 32.0f}, kSeconds);
    REQUIRE(leftEdge);
    REQUIRE(rightEdge);
    const int row = field.side / 2 - leftEdge->region.z;
    const int rightRow = field.side / 2 - rightEdge->region.z;
    const float onLeft = leftEdge->heights[static_cast<std::size_t>(
        row * leftEdge->region.width + (field.side - 1 - leftEdge->region.x)
    )];
    const float onRight = rightEdge->heights[static_cast<std::size_t>(
        rightRow * rightEdge->region.width + (0 - rightEdge->region.x)
    )];
    CHECK(onLeft == doctest::Approx(onRight).epsilon(1e-4));

    // Без шума кисть ничего не меняет.
    TerrainBrush empty = brush;
    empty.noise = nullptr;
    const auto unchanged = sculptTerrain(field, TerrainTool::Noise, empty, center, kSeconds);
    REQUIRE(unchanged);
    for (int z = 0; z < unchanged->region.height; ++z) {
        for (int x = 0; x < unchanged->region.width; ++x) {
            CHECK(
                unchanged->heights[static_cast<std::size_t>(z * unchanged->region.width + x)]
                == field.at(unchanged->region.x + x, unchanged->region.z + z)
            );
        }
    }
}

TEST_CASE("Terrain brush: raising for a second lifts the centre by its rate, smoothing and flattening level it")
{
    TerrainData data = makeTerrain(smallSettings(), kGround);
    const TerrainBrush brush{.radius = 6.0f, .strength = 1.0f, .falloff = 0.5f};
    const Vec2 center(32.0f, 32.0f);
    const auto raised = sculptTerrain(terrainHeightField(data), TerrainTool::Raise, brush, center, 1.0f);
    REQUIRE(raised);
    const TerrainRegion& region = raised->region;
    // Область - квадрат вокруг круга.
    CHECK(region.width == region.height);
    CHECK(
        static_cast<float>(region.width) * kSize / static_cast<float>(kMinTerrainResolution)
        == doctest::Approx(2.0f * brush.radius).epsilon(0.1)
    );
    const std::size_t middle = static_cast<std::size_t>((region.height / 2) * region.width + region.width / 2);
    CHECK(raised->heights[middle] == doctest::Approx(kGround + kTerrainRaiseRate).epsilon(0.001));
    // Угол квадрата - вне круга: не тронут.
    CHECK(raised->heights.front() == doctest::Approx(kGround).epsilon(0.001));
    CHECK(sculptTerrain(terrainHeightField(data), TerrainTool::Raise, brush, {-50.0f, 10.0f}, 1.0f) == std::nullopt);
    CHECK(sculptTerrain(terrainHeightField(data), TerrainTool::Paint, brush, center, 1.0f) == std::nullopt);

    // Пила: сглаживание уменьшает разброс высот.
    const int samples = terrainSamples(data.settings);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(
                data.settings,
                kGround + ((x + z) % 2 == 0 ? 2.0f : -2.0f)
            );
        }
    }
    const auto variance = [](const std::vector<float>& heights) {
        float mean = 0.0f;
        for (const float height : heights) {
            mean += height;
        }
        mean /= static_cast<float>(heights.size());
        float sum = 0.0f;
        for (const float height : heights) {
            sum += (height - mean) * (height - mean);
        }

        return sum / static_cast<float>(heights.size());
    };
    const TerrainBrush wide{.radius = 6.0f, .strength = 1.0f, .falloff = 0.0f};
    const auto smoothed = sculptTerrain(terrainHeightField(data), TerrainTool::Smooth, wide, center, 0.1f);
    REQUIRE(smoothed);
    std::vector<float> before;
    for (int row = 0; row < smoothed->region.height; ++row) {
        for (int column = 0; column < smoothed->region.width; ++column) {
            before.push_back(heightOf(data, smoothed->region.x + column, smoothed->region.z + row));
        }
    }
    CHECK(variance(smoothed->heights) < variance(before) * 0.5f);

    // Выравнивание и высота кисти тянут к своей цели.
    const auto flattened = sculptTerrain(terrainHeightField(data), TerrainTool::Flatten, wide, center, 2.0f, 30.0f);
    REQUIRE(flattened);
    CHECK(flattened->heights[middle] == doctest::Approx(30.0f).epsilon(0.001));
    TerrainBrush high = wide;
    high.height = 50.0f;
    const auto set = sculptTerrain(terrainHeightField(data), TerrainTool::SetHeight, high, center, 2.0f);
    REQUIRE(set);
    CHECK(set->heights[middle] == doctest::Approx(50.0f).epsilon(0.001));
}

TEST_CASE("Terrain settings: a new resolution keeps the relief, layers keep or give up their weights")
{
    TerrainData data = makeTerrain(smallSettings({{1}, {2}}), kGround);
    const int samples = terrainSamples(data.settings);
    // Склон вдоль x от 0 до 64 м и камень на половине z >= 32.
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(
                data.settings,
                static_cast<float>(x) / static_cast<float>(samples - 1) * 64.0f
            );
        }
    }
    const int texels = data.settings.weightResolution;
    for (int texel = texels * texels / 2; texel < texels * texels; ++texel) {
        data.weights[0][static_cast<std::size_t>(texel)] = 0;
        data.weights[1][static_cast<std::size_t>(texel)] = kFullTerrainWeight;
    }

    TerrainSettings finer = data.settings;
    finer.resolution = kMinTerrainResolution * 2;
    finer.weightResolution = kMinTerrainWeightResolution * 2;
    finer.maxHeight = 200.0f;
    std::string error;
    REQUIRE(resizeTerrain(data, finer, error));
    REQUIRE(data.heights.size() == static_cast<std::size_t>(terrainSamples(finer) * terrainSamples(finer)));
    CHECK(heightOf(data, 256, 100) == doctest::Approx(32.0f).epsilon(0.01));
    CHECK(heightOf(data, 512, 0) == doctest::Approx(64.0f).epsilon(0.01));
    const int finerTexels = finer.weightResolution;
    CHECK(data.weights[1][static_cast<std::size_t>((finerTexels - 1) * finerTexels)] == kFullTerrainWeight);
    CHECK(data.weights[0][0] == kFullTerrainWeight);

    // Третий слой - пуст; убрали первый - его вес достаётся оставшимся.
    TerrainSettings three = finer;
    three.layers.push_back({3});
    REQUIRE(resizeTerrain(data, three, error));
    REQUIRE(data.weights.size() == 3);
    CHECK(data.weights[2][0] == 0);
    TerrainSettings withoutFirst = three;
    withoutFirst.layers.erase(withoutFirst.layers.begin());
    REQUIRE(resizeTerrain(data, withoutFirst, error));
    REQUIRE(data.weights.size() == 2);
    // Был только первый слой: вес уходит в новый первый (бывший второй).
    CHECK(data.weights[0][0] == kFullTerrainWeight);
    CHECK(data.weights[0][static_cast<std::size_t>((finerTexels - 1) * finerTexels)] == kFullTerrainWeight);

    TerrainSettings broken = withoutFirst;
    broken.resolution = 300;
    CHECK_FALSE(resizeTerrain(data, broken, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE_FIXTURE(Fixture, "Terrain editing: a stroke is one undo step, written to the file, undone and redone")
{
    REQUIRE(editing().target() == terrain);
    editing().tool = TerrainTool::Raise;
    editing().brush = {.radius = 4.0f, .strength = 1.0f, .falloff = 0.25f};
    stroke(20.0f, 20.0f, 0.5f);
    const float raised = heightOf(cached(), sampleAt(20.0f), sampleAt(20.0f));
    CHECK(raised == doctest::Approx(kGround + 0.5f * kTerrainRaiseRate).epsilon(0.01));
    CHECK(heightOf(cached(), sampleAt(40.0f), sampleAt(40.0f)) == doctest::Approx(kGround).epsilon(0.001));
    CHECK(*terrain->heightAt(20.0f, 20.0f) == doctest::Approx(raised).epsilon(0.001));
    // В файле - то же.
    {
        std::ifstream file(directory / "ground.yterrain", std::ios::binary);
        const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        std::string error;
        const std::optional<TerrainData> written = terrainFromBytes(bytes, error);
        REQUIRE(written);
        CHECK(heightOf(*written, sampleAt(20.0f), sampleAt(20.0f)) == doctest::Approx(raised).epsilon(0.001));
    }

    REQUIRE(session.undo());
    CHECK(heightOf(cached(), sampleAt(20.0f), sampleAt(20.0f)) == doctest::Approx(kGround).epsilon(0.001));
    CHECK(*terrain->heightAt(20.0f, 20.0f) == doctest::Approx(kGround).epsilon(0.001));
    REQUIRE(session.redo());
    CHECK(heightOf(cached(), sampleAt(20.0f), sampleAt(20.0f)) == doctest::Approx(raised).epsilon(0.001));

    // Выравнивание - к высоте под началом штриха.
    editing().tool = TerrainTool::Flatten;
    editing().brush = {.radius = 12.0f, .strength = 1.0f, .falloff = 0.0f};
    REQUIRE(editing().beginStroke({20.0f, raised, 20.0f}));
    for (int frame = 0; frame < 120; ++frame) {
        editing().continueStroke({24.0f, raised, 20.0f}, 1.0f / 60.0f);
    }
    REQUIRE(editing().endStroke());
    CHECK(heightOf(cached(), sampleAt(30.0f), sampleAt(20.0f)) == doctest::Approx(raised).epsilon(0.01));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain editing: painting keeps weights whole, holes cut and fill, a play session has no brushes"
)
{
    editing().tool = TerrainTool::Paint;
    editing().brush = {.radius = 6.0f, .strength = 1.0f, .falloff = 0.25f, .layer = 1};
    stroke(32.0f, 32.0f, 1.0f);
    CHECK(terrain->layerAt(32.0f, 32.0f) == 1);
    CHECK(terrain->layerAt(5.0f, 5.0f) == 0);
    const TerrainData& painted = cached();
    for (std::size_t texel = 0; texel < painted.weights[0].size(); ++texel) {
        CHECK(painted.weights[0][texel] + painted.weights[1][texel] == kFullTerrainWeight);
    }

    editing().tool = TerrainTool::CutHoles;
    editing().brush = {.radius = 3.0f, .strength = 0.2f, .falloff = 0.5f};
    stroke(10.0f, 50.0f, 0.1f);
    CHECK(terrain->holeAt(10.0f, 50.0f));
    CHECK_FALSE(terrain->holeAt(10.0f, 45.0f));
    editing().tool = TerrainTool::FillHoles;
    stroke(10.0f, 50.0f, 0.1f);
    CHECK_FALSE(terrain->holeAt(10.0f, 50.0f));

    // Узел без ландшафта - кистям нечего править.
    session.selection().clear();
    CHECK(editing().target() == nullptr);
    CHECK_FALSE(editing().beginStroke({1.0f, kGround, 1.0f}));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain editing: the detail brush plants and mows a kind under it, a stroke is one undo step"
)
{
    TerrainSettings settings = smallSettings({{grass}});
    settings.detailResolution = kMinTerrainDetailResolution;
    settings.details = {{.mesh = {builtin::kCubeMesh}}, {.mesh = {builtin::kSphereMesh}}};
    REQUIRE(TerrainFileWriter().write(directory / "meadow.yterrain", makeTerrain(settings, kGround)));
    const ResourceId meadow = session.project()->resources().add("meadow.yterrain");
    auto& node = session.scene().root()->addChild<Node3D>("Meadow");
    node.addComponent<Terrain>().data = {meadow};
    session.scene().updateTransforms();
    session.selection().select(node.id());
    // Тексель плотности - метр.
    const auto densityAt = [&](int kind, float x, float z) {
        const auto* data = session.resources().find<TerrainData>(meadow);
        REQUIRE(data);
        const int side = data->settings.detailResolution;
        const auto texel = static_cast<std::size_t>(static_cast<int>(z) * side + static_cast<int>(x));

        return static_cast<float>(data->densities[static_cast<std::size_t>(kind)][texel])
               / static_cast<float>(kFullTerrainDensity);
    };

    editing().tool = TerrainTool::PaintDetails;
    editing().brush = {.radius = 4.0f, .strength = 1.0f, .falloff = 0.0f, .detail = 1};
    stroke(20.0f, 20.0f, 0.25f);
    const float planted = 0.25f * kTerrainPaintRate;
    CHECK(densityAt(1, 20.0f, 20.0f) == doctest::Approx(planted).epsilon(0.02));
    CHECK(densityAt(1, 30.0f, 20.0f) == 0.0f);
    CHECK(densityAt(0, 20.0f, 20.0f) == 0.0f);

    editing().tool = TerrainTool::EraseDetails;
    stroke(20.0f, 20.0f, 0.1f);
    CHECK(densityAt(1, 20.0f, 20.0f) == doctest::Approx(planted - 0.1f * kTerrainPaintRate).epsilon(0.03));

    REQUIRE(session.undo());
    CHECK(densityAt(1, 20.0f, 20.0f) == doctest::Approx(planted).epsilon(0.02));
    REQUIRE(session.undo());
    CHECK(densityAt(1, 20.0f, 20.0f) == 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "Terrain editing: Create > Terrain makes a node with a new file, centred under the view")
{
    session.setViewRay({Vec3(100.0f, 50.0f, 100.0f), glm::normalize(Vec3(0.0f, -1.0f, 0.0f))});
    Node3D* node = createTerrain(session, SnapSettings{});
    REQUIRE(node);
    const auto* made = node->getComponent<Terrain>();
    REQUIRE(made);
    CHECK(node->getComponent<TerrainCollider>());
    REQUIRE(session.project()->resources().path(made->data.id));
    CHECK(session.project()->resources().path(made->data.id)->filename() == "Terrain.yterrain");
    session.scene().updateTransforms();
    const float half = TerrainSettings{}.size * 0.5f;
    CHECK(node->worldPosition().x == doctest::Approx(100.0f - half));
    CHECK(node->worldPosition().z == doctest::Approx(100.0f - half));
    // Второй - в свой файл.
    Node3D* second = createTerrain(session, SnapSettings{});
    REQUIRE(second);
    CHECK(
        session.project()->resources().path(second->getComponent<Terrain>()->data.id)->filename()
        == "Terrain 2.yterrain"
    );
}

namespace {

double totalOf(const std::vector<float>& heights)
{
    double sum = 0.0;
    for (const float height : heights) {
        sum += height;
    }

    return sum;
}

// Самый крутой уклон между соседями сетки, градусы.
float steepestSlope(const ErosionGrid& grid)
{
    float steepest = 0.0f;
    for (int z = 0; z < grid.height; ++z) {
        for (int x = 0; x < grid.width; ++x) {
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx;
                    const int nz = z + dz;
                    if ((dx == 0 && dz == 0) || nx < 0 || nz < 0 || nx >= grid.width || nz >= grid.height) {
                        continue;
                    }
                    const float rise = grid.heights[static_cast<std::size_t>(z * grid.width + x)]
                                       - grid.heights[static_cast<std::size_t>(nz * grid.width + nx)];
                    const float run = grid.step * std::sqrt(static_cast<float>(dx * dx + dz * dz));
                    steepest = std::max(steepest, glm::degrees(std::atan(rise / run)));
                }
            }
        }
    }

    return steepest;
}

ErosionGrid flatGrid(int side, float step, float height)
{
    const auto count = static_cast<std::size_t>(side * side);

    return {
        .width = side,
        .height = side,
        .step = step,
        .heights = std::vector<float>(count, height),
        .force = std::vector<float>(count, 1.0f),
    };
}

} // namespace

TEST_CASE("Terrain erosion: thermal erosion leaves no slope steeper than its angle of repose, the ground stays")
{
    // Столб 12 м на ровном месте, клетки по 0.5 м.
    ErosionGrid grid = flatGrid(41, 0.5f, 5.0f);
    for (int z = 18; z <= 22; ++z) {
        for (int x = 18; x <= 22; ++x) {
            grid.heights[static_cast<std::size_t>(z * grid.width + x)] = 17.0f;
        }
    }
    const double before = totalOf(grid.heights);
    REQUIRE(steepestSlope(grid) > 80.0f);
    constexpr float kRepose = 35.0f;
    erodeThermal(grid, kRepose, 20.0f);
    CHECK(steepestSlope(grid) <= kRepose + 1.0f);
    CHECK(totalOf(grid.heights) == doctest::Approx(before).epsilon(1e-6));
    // Столб осел, а не исчез: середина всё ещё выше подножия.
    CHECK(grid.heights[static_cast<std::size_t>(20 * grid.width + 20)] > 6.0f);

    // Где сила кисти 0, земля не срывается.
    ErosionGrid held = flatGrid(9, 1.0f, 0.0f);
    held.heights[40] = 10.0f;
    held.force[40] = 0.0f;
    erodeThermal(held, kRepose, 1.0f);
    CHECK(held.heights[40] == 10.0f);
}

TEST_CASE("Terrain erosion: water carries ground downhill without changing its total, one seed one picture")
{
    // Склон: вдоль +z поднимается на 0.5 м за метр, с буграми поперёк.
    constexpr int kSide = 64;
    ErosionGrid grid = flatGrid(kSide, 1.0f, 0.0f);
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            grid.heights[static_cast<std::size_t>(z * kSide + x)] = 0.5f * static_cast<float>(z)
                                                                    + 0.5f * std::sin(static_cast<float>(x) * 0.7f);
        }
    }
    const std::vector<float> start = grid.heights;
    ErosionGrid same = grid;
    constexpr std::uint32_t kSeed = 7;
    erodeHydraulic(grid, 10.0f, kSeed);
    erodeHydraulic(same, 10.0f, kSeed);
    CHECK(same.heights == grid.heights);
    CHECK(totalOf(grid.heights) == doctest::Approx(totalOf(start)).epsilon(1e-5));
    // Земля переехала вниз по склону: первый момент вдоль z уменьшился.
    double moment = 0.0;
    float largest = 0.0f;
    for (int z = 0; z < kSide; ++z) {
        for (int x = 0; x < kSide; ++x) {
            const auto index = static_cast<std::size_t>(z * kSide + x);
            moment += static_cast<double>(z) * (grid.heights[index] - start[index]);
            largest = std::max(largest, std::abs(grid.heights[index] - start[index]));
        }
    }
    CHECK(moment < 0.0);
    CHECK(largest > 0.01f);
    // Другое зерно - другая картина.
    ErosionGrid other = flatGrid(kSide, 1.0f, 0.0f);
    other.heights = start;
    erodeHydraulic(other, 10.0f, kSeed + 1);
    CHECK(other.heights != grid.heights);
}

TEST_CASE("Terrain brush: a stamp raises by its mask, the top of the picture towards +Z")
{
    // 2 x 2: белый только верхний левый пиксель.
    const std::vector<std::uint8_t> rgba{
        255,
        255,
        255,
        255,
        0,
        0,
        0,
        255, //
        0,
        0,
        0,
        255,
        0,
        0,
        0,
        255,
    };
    TerrainBrush brush{.radius = 6.0f, .strength = 1.0f, .falloff = 0.0f};
    brush.stamp = makeTerrainStamp(2, 2, rgba);
    REQUIRE(brush.stamp);
    CHECK(makeTerrainStamp(4, 4, rgba) == nullptr);
    CHECK(terrainBrushWeight(brush, Vec2(-3.0f, 3.0f)) == doctest::Approx(1.0f));
    CHECK(terrainBrushWeight(brush, Vec2(3.0f, 3.0f)) == doctest::Approx(0.0f));
    CHECK(terrainBrushWeight(brush, Vec2(-3.0f, -3.0f)) == doctest::Approx(0.0f));
    CHECK(terrainBrushWeight(brush, Vec2(-7.0f, 3.0f)) == 0.0f);
    // Поворот на 90 градусов уводит белый угол из (-x, +z) в (-x, -z).
    brush.stampRotation = 90.0f;
    CHECK(terrainBrushWeight(brush, Vec2(-3.0f, -3.0f)) == doctest::Approx(1.0f));
    brush.stampRotation = 0.0f;

    const TerrainData data = makeTerrain(smallSettings(), kGround);
    const Vec2 center(32.0f, 32.0f);
    const auto raised = sculptTerrain(terrainHeightField(data), TerrainTool::Raise, brush, center, 1.0f);
    REQUIRE(raised);
    const auto heightAt = [&](float x, float z) {
        const int column = sampleAt(x) - raised->region.x;
        const int row = sampleAt(z) - raised->region.z;

        return raised->heights[static_cast<std::size_t>(row * raised->region.width + column)];
    };
    CHECK(heightAt(29.0f, 35.0f) == doctest::Approx(kGround + kTerrainRaiseRate).epsilon(0.001));
    CHECK(heightAt(35.0f, 35.0f) == doctest::Approx(kGround).epsilon(0.001));
    CHECK(heightAt(29.0f, 29.0f) == doctest::Approx(kGround).epsilon(0.001));
}

TEST_CASE("Terrain brush: terraces make flat ledges, rules keep a layer off steep slopes and off another layer")
{
    CHECK(terraceHeight(2.5f, 2.0f, 0.5f) == doctest::Approx(2.0f));
    CHECK(terraceHeight(3.0f, 2.0f, 0.5f) == doctest::Approx(2.0f));
    CHECK(terraceHeight(3.99f, 2.0f, 0.5f) == doctest::Approx(4.0f).epsilon(0.01));
    float previous = terraceHeight(0.0f, 2.0f, 0.7f);
    for (float height = 0.0f; height < 10.0f; height += 0.05f) {
        const float terraced = terraceHeight(height, 2.0f, 0.7f);
        CHECK(terraced >= previous - 1e-4f);
        previous = terraced;
    }

    // Ровно до x = 32 м, дальше склон 45 градусов.
    TerrainData data = makeTerrain(smallSettings({{1}, {2}}), kGround);
    const int samples = terrainSamples(data.settings);
    const float step = kSize / static_cast<float>(kMinTerrainResolution);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float metres = static_cast<float>(x) * step;
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(
                data.settings,
                kGround + std::max(metres - 32.0f, 0.0f)
            );
        }
    }
    TerrainBrush brush{.radius = 30.0f, .strength = 1.0f, .falloff = 0.0f, .layer = 1};
    brush.rule.bySlope = true;
    brush.rule.maxSlope = 30.0f;
    const Vec2 center(32.0f, 32.0f);
    const auto painted = paintTerrain(data, brush, center, 1.0f);
    REQUIRE(painted);
    const float texel = kSize / static_cast<float>(data.settings.weightResolution);
    const auto weightAt = [&](const TerrainWeightEdit& edit, float x, float z) {
        const int column = static_cast<int>(x / texel) - edit.region.x;
        const int row = static_cast<int>(z / texel) - edit.region.z;

        return edit.weights[static_cast<std::size_t>(row * edit.region.width + column)];
    };
    CHECK(weightAt(*painted, 16.0f, 32.0f) == doctest::Approx(1.0f));
    CHECK(weightAt(*painted, 48.0f, 32.0f) == 0.0f);

    // Слой 1 лежит слева; краска слоя 0 с "не поверх слоя 1" туда не идёт.
    const int texels = data.settings.weightResolution;
    for (int z = 0; z < texels; ++z) {
        for (int x = 0; x < texels; ++x) {
            const auto index = static_cast<std::size_t>(z * texels + x);
            const bool left = x < texels / 2;
            data.weights[0][index] = left ? 0 : kFullTerrainWeight;
            data.weights[1][index] = left ? kFullTerrainWeight : 0;
        }
    }
    TerrainBrush avoiding{.radius = 30.0f, .strength = 1.0f, .falloff = 0.0f, .layer = 0};
    avoiding.rule.avoidLayer = 1;
    const auto kept = paintTerrain(data, avoiding, center, 1.0f);
    REQUIRE(kept);
    CHECK(weightAt(*kept, 16.0f, 32.0f) == 0.0f);
    CHECK(weightAt(*kept, 48.0f, 32.0f) == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "Terrain editing: a stroke over an edge keeps the edge heights of both terrains equal")
{
    // Сосед справа - свой файл на той же сетке, на 2 м выше.
    REQUIRE(
        TerrainFileWriter()
            .write(directory / "east.yterrain", makeTerrain(smallSettings({{grass}, {rock}}), kGround - 2.0f))
    );
    const ResourceId east = session.project()->resources().add("east.yterrain");
    auto& eastNode = session.scene().root()->addChild<Node3D>("East");
    eastNode.transform().setPosition({kSize, 2.0f, 0.0f});
    auto& eastTerrain = eastNode.addComponent<Terrain>();
    eastTerrain.data = {east};
    session.scene().updateTransforms();
    const auto eastData = [&]() -> const TerrainData& {
        const auto* data = session.resources().find<TerrainData>(east);
        REQUIRE(data);

        return *data;
    };
    const int last = kMinTerrainResolution;
    const auto edgesMatch = [&] {
        for (int z = 0; z <= last; ++z) {
            // Земля мира: у соседа - на 2 м выше узла.
            REQUIRE(heightOf(cached(), last, z) == doctest::Approx(heightOf(eastData(), 0, z) + 2.0f).epsilon(1e-4));
        }
    };

    editing().tool = TerrainTool::Raise;
    editing().brush = {.radius = 6.0f, .strength = 1.0f, .falloff = 0.5f};
    stroke(kSize - 1.0f, 32.0f, 0.5f);
    CHECK(heightOf(cached(), last, sampleAt(32.0f)) > kGround + 0.5f);
    CHECK(heightOf(eastData(), 0, sampleAt(32.0f)) + 2.0f > kGround + 0.5f);
    edgesMatch();
    // Сглаживание у стыка: соседи читают разные точки, а край - общий.
    editing().tool = TerrainTool::Smooth;
    stroke(kSize + 1.0f, 30.0f, 0.5f);
    edgesMatch();
    // Один шаг отмены - для обоих.
    REQUIRE(session.undo());
    REQUIRE(session.undo());
    CHECK(heightOf(cached(), last, sampleAt(32.0f)) == doctest::Approx(kGround).epsilon(1e-4));
    CHECK(heightOf(eastData(), 0, sampleAt(32.0f)) == doctest::Approx(kGround - 2.0f).epsilon(1e-4));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain editing: cut by mesh makes holes only where the mesh passes through, fill undoes it"
)
{
    // Куб 4 м наполовину в земле и куб над землёй.
    auto& buried = session.scene().root()->addChild<Node3D>("Buried");
    buried.transform().setPosition({20.0f, kGround, 20.0f});
    buried.transform().setScale(Vec3(4.0f));
    buried.addComponent<MeshRenderer>().setMesh(ResourceRef{builtin::kCubeMesh});
    auto& floating = session.scene().root()->addChild<Node3D>("Floating");
    floating.transform().setPosition({44.0f, kGround + 5.0f, 44.0f});
    floating.transform().setScale(Vec3(4.0f));
    floating.addComponent<MeshRenderer>().setMesh(ResourceRef{builtin::kCubeMesh});
    session.scene().updateTransforms();

    session.selection().select(buried.id());
    session.selection().toggle(floating.id());
    REQUIRE(editing().selectionHasMeshes());
    editing().holeMargin = 0.0f;
    REQUIRE(editing().holesByMeshes(true));
    CHECK(terrain->holeAt(20.0f, 20.0f));
    CHECK(terrain->holeAt(21.5f, 18.5f));
    CHECK_FALSE(terrain->holeAt(23.0f, 20.0f));
    CHECK_FALSE(terrain->holeAt(44.0f, 44.0f));
    CHECK(heightOf(cached(), sampleAt(20.0f), sampleAt(20.0f)) == doctest::Approx(kGround).epsilon(1e-4));

    // Запас - дыра шире следа.
    REQUIRE(session.undo());
    CHECK_FALSE(terrain->holeAt(20.0f, 20.0f));
    editing().holeMargin = 2.0f;
    REQUIRE(editing().holesByMeshes(true));
    CHECK(terrain->holeAt(23.0f, 20.0f));
    CHECK_FALSE(terrain->holeAt(25.0f, 20.0f));

    // Засыпать под мешами - дыр нет, это отдельный шаг отмены.
    REQUIRE(editing().holesByMeshes(false));
    CHECK_FALSE(terrain->holeAt(20.0f, 20.0f));
    CHECK_FALSE(terrain->holeAt(23.0f, 20.0f));
    REQUIRE(session.undo());
    CHECK(terrain->holeAt(20.0f, 20.0f));
    CHECK_FALSE(editing().holesByMeshes(true));
}

TEST_CASE("Terrain maps: heights through a 16-bit PNG come back the same, weights through an 8-bit PNG")
{
    TerrainData data = makeTerrain(smallSettings({{1}, {2}, {3}}), kGround);
    const int samples = terrainSamples(data.settings);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(
                data.settings,
                kGround + 5.0f * std::sin(static_cast<float>(x) * 0.1f) + 0.1f * static_cast<float>(z)
            );
        }
    }
    const HeightImage image = terrainHeightImage(data);
    CHECK(image.width == samples);
    // Верх картинки - +Z: последняя строка карты.
    CHECK(image.values[static_cast<std::size_t>(samples - 1)] == data.heights.back());
    std::string error;
    const auto decoded = heightImageFromBytes(heightImageBytes(image, ".png"), ".png", error);
    REQUIRE_MESSAGE(decoded, error);
    TerrainData loaded = makeTerrain(smallSettings({{1}, {2}, {3}}), 0.0f);
    REQUIRE(applyTerrainHeightImage(loaded, *decoded));
    CHECK(loaded.heights == data.heights);
    // Вдвое меньшая картинка растягивается на сетку по прямой.
    const HeightImage small{.width = 2, .height = 2, .values = {0, 0, 65535, 65535}};
    REQUIRE(applyTerrainHeightImage(loaded, small));
    CHECK(heightOf(loaded, 0, 0) == doctest::Approx(100.0f));
    CHECK(heightOf(loaded, 0, samples - 1) == doctest::Approx(0.0f));
    CHECK(heightOf(loaded, 3, samples / 2) == doctest::Approx(50.0f).epsilon(0.01));

    // Вес слоя 1: левая половина - он один; остальные делят остаток.
    const int texels = data.settings.weightResolution;
    WeightImage weights{.width = texels, .height = texels, .values = {}};
    weights.values.resize(static_cast<std::size_t>(texels * texels));
    for (int y = 0; y < texels; ++y) {
        for (int x = 0; x < texels; ++x) {
            weights.values[static_cast<std::size_t>(y * texels + x)] = x < texels / 2 ? 255 : 0;
        }
    }
    const auto readBack = weightImageFromBytes(weightImageBytes(weights), error);
    REQUIRE_MESSAGE(readBack, error);
    CHECK(*readBack == weights);
    REQUIRE(applyTerrainWeightImage(data, 1, *readBack));
    CHECK(data.weights[1][0] == kFullTerrainWeight);
    CHECK(data.weights[1][static_cast<std::size_t>(texels - 1)] == 0);
    for (std::size_t texel = 0; texel < data.weights[0].size(); ++texel) {
        REQUIRE(data.weights[0][texel] + data.weights[1][texel] + data.weights[2][texel] == kFullTerrainWeight);
    }
    CHECK(terrainWeightImage(data, 1) == weights);
    CHECK_FALSE(applyTerrainWeightImage(data, 5, weights));
}
