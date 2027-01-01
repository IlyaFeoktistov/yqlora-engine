#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/physics/PhysicsSettings.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainCollider.hpp>
#include <yqlora/terrain/TerrainData.hpp>
#include <yqlora/terrain/TerrainEditing.hpp>
#include <yqlora/terrain/TerrainLayerFile.hpp>
#include <yqlora/terrain/TerrainLod.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
constexpr float kGround = 5.0f;
constexpr float kBallRadius = 0.5f;
// Ландшафт 64 м, отсчёт через 0.25 м; ледяной слой - на половине z >= 32.
constexpr float kSize = 64.0f;
constexpr float kIceFrom = 32.0f;
constexpr PhysicsMaterialData kIce{.friction = 0.05f};
// Склон, на котором держит трение больше tan(25°) = 0.47: материал по
// умолчанию (0.6) держит, лёд - нет.
constexpr float kSlopeDegrees = 25.0f;
constexpr int kGrassLayer = 0;
constexpr int kIceLayer = 1;

struct Fixture {
    Fixture()
    {
        REQUIRE(writePhysicsMaterialFile(directory / "ice.yphysmat", kIce));
        REQUIRE(writeTerrainLayerFile(directory / "grass.yterrainlayer", {}));
        REQUIRE(Project::create(directory, "Game", registry));
        project.emplace(*Project::open(directory, registry));
        services.setProject(&*project);
        const ResourceId ice = project->resources().id("ice.yphysmat");
        REQUIRE(writeTerrainLayerFile(directory / "ice.yterrainlayer", {.physicsMaterial = {ice}}));
        iceLayer = project->resources().add("ice.yterrainlayer");
        grassLayer = project->resources().id("grass.yterrainlayer");
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    ~Fixture()
    {
        services.setProject(nullptr);
    }

    // Ландшафт kSize на высоте kGround с травой и льдом (лёд при z >=
    // kIceFrom); shape меняет высоты и дыры перед записью. Файл file -
    // ресурс проекта.
    ResourceId terrainFile(const std::string& file, const std::function<void(TerrainData&)>& shape = {})
    {
        TerrainSettings settings;
        settings.size = kSize;
        settings.resolution = kMinTerrainResolution;
        settings.weightResolution = kMinTerrainWeightResolution;
        settings.minHeight = 0.0f;
        settings.maxHeight = 100.0f;
        settings.layers = {{grassLayer}, {iceLayer}};
        TerrainData data = makeTerrain(settings, kGround);
        const int texels = settings.weightResolution;
        const int iceRow = static_cast<int>(kIceFrom / kSize * static_cast<float>(texels));
        for (int z = iceRow; z < texels; ++z) {
            for (int x = 0; x < texels; ++x) {
                const auto texel = static_cast<std::size_t>(z * texels + x);
                data.weights[kGrassLayer][texel] = 0;
                data.weights[kIceLayer][texel] = kFullTerrainWeight;
            }
        }
        if (shape) {
            shape(data);
        }
        TerrainFileWriter writer;
        REQUIRE(writer.write(directory / file, data));

        return project->resources().add(file);
    }

    Terrain& addTerrain(ResourceId file, const std::string& name = "Ground")
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        auto& terrain = node.addComponent<Terrain>();
        terrain.data = {file};
        node.addComponent<TerrainCollider>();

        return terrain;
    }

    Node3D& ball(const Vec3& at)
    {
        auto& node = scene.root()->addChild<Node3D>("Ball");
        node.transform().setPosition(at);
        node.addComponent<RigidBody>().setInterpolation(false);
        node.addComponent<SphereCollider>().setRadius(kBallRadius);

        return node;
    }

    Node3D& box(const Vec3& at, const Quat& rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f))
    {
        auto& node = scene.root()->addChild<Node3D>("Box");
        node.transform().setPosition(at);
        node.transform().setRotation(rotation);
        node.addComponent<RigidBody>().setInterpolation(false);
        node.addComponent<BoxCollider>();

        return node;
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            scene.advance(kFrame);
        }
    }

    PhysicsWorld& physics()
    {
        return *scene.system<PhysicsWorld>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    std::filesystem::path directory = test::freshDirectory("terrain physics");
    std::optional<Project> project;
    Scene scene{services};
    ResourceId grassLayer = 0;
    ResourceId iceLayer = 0;
};

// Холмы: высота по синусам, всюду в пределах kGround +- 2 м.
void hills(TerrainData& data)
{
    const int samples = terrainSamples(data.settings);
    const float spacing = data.settings.size / static_cast<float>(data.settings.resolution);
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float height = kGround + std::sin(static_cast<float>(x) * spacing * 0.3f)
                                 + std::cos(static_cast<float>(z) * spacing * 0.2f);
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(data.settings, height);
        }
    }
}

// Склон kSlopeDegrees: высота растёт вдоль +X.
void slope(TerrainData& data)
{
    const int samples = terrainSamples(data.settings);
    const float spacing = data.settings.size / static_cast<float>(data.settings.resolution);
    const float rise = std::tan(glm::radians(kSlopeDegrees));
    for (int z = 0; z < samples; ++z) {
        for (int x = 0; x < samples; ++x) {
            const float height = 1.0f + static_cast<float>(x) * spacing * rise;
            data.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(data.settings, height);
        }
    }
}

// Область отсчётов вокруг точки (x, z) метров ландшафта радиусом radius метров.
TerrainRegion samplesAround(float x, float z, float radius)
{
    const float spacing = kSize / static_cast<float>(kMinTerrainResolution);
    const auto first = [&](float at) {
        return static_cast<int>(std::floor((at - radius) / spacing));
    };
    const int side = static_cast<int>(std::ceil(2.0f * radius / spacing)) + 1;

    return {.x = first(x), .z = first(z), .width = side, .height = side};
}

} // namespace

TEST_CASE("Terrain editing: heights, holes and weights change only their region, weights keep their sum")
{
    TerrainSettings settings;
    settings.size = kSize;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    settings.layers = {{}, {}, {}};
    TerrainData data = makeTerrain(settings, kGround);
    const TerrainData before = data;
    const TerrainRegion region{.x = 10, .z = 20, .width = 3, .height = 2};
    const std::vector<float> heights(6, 12.0f);
    REQUIRE(setTerrainHeights(data, region, heights));
    const int samples = terrainSamples(settings);
    CHECK(
        terrainHeight(settings, data.heights[static_cast<std::size_t>(21 * samples + 12)])
        == doctest::Approx(12.0f).epsilon(0.001)
    );
    CHECK(data.heights[static_cast<std::size_t>(21 * samples + 13)] == before.heights[0]);
    CHECK(data.heights[static_cast<std::size_t>(22 * samples + 12)] == before.heights[0]);
    // Не та длина значений или область за картой - ничего не меняется.
    CHECK_FALSE(setTerrainHeights(data, region, std::vector<float>(5, 0.0f)));
    CHECK_FALSE(setTerrainHeights(data, {.x = samples - 2, .z = 0, .width = 3, .height = 1}, heights));
    CHECK_FALSE(setTerrainHoles(data, {.x = -1, .z = 0, .width = 1, .height = 1}, std::vector<std::uint8_t>(1, 1)));

    REQUIRE(setTerrainHoles(data, {.x = 5, .z = 5, .width = 1, .height = 1}, std::vector<std::uint8_t>{7}));
    CHECK(data.holes[static_cast<std::size_t>(5 * samples + 5)] == kTerrainHole);
    CHECK(data.heights == [&] {
        TerrainData expected = before;
        setTerrainHeights(expected, region, heights);

        return expected.heights;
    }());

    // Слой 1 на 0.6: остальные делят остаток в прежней пропорции (тут весь
    // остаток - у слоя 0), сумма полная.
    const int texels = settings.weightResolution;
    REQUIRE(setTerrainLayerWeights(data, 1, {.x = 0, .z = 0, .width = 2, .height = 1}, std::vector<float>{0.6f, 1.0f}));
    CHECK(data.weights[1][0] == 153);
    CHECK(data.weights[0][0] == 102);
    CHECK(data.weights[1][1] == kFullTerrainWeight);
    CHECK(data.weights[0][1] == 0);
    REQUIRE(setTerrainLayerWeights(data, 2, {.x = 0, .z = 0, .width = 1, .height = 1}, std::vector<float>{0.5f}));
    for (int texel = 0; texel < texels; ++texel) {
        int sum = 0;
        for (const auto& layer : data.weights) {
            sum += layer[static_cast<std::size_t>(texel)];
        }
        CHECK(sum == kFullTerrainWeight);
    }
    CHECK(data.weights[2][0] == 128);
    // Пропорция слоёв 0 и 1 (102 : 153) сохранилась в остатке 127.
    CHECK(data.weights[1][0] > data.weights[0][0]);
    CHECK_FALSE(setTerrainLayerWeights(data, 3, {.x = 0, .z = 0, .width = 1, .height = 1}, std::vector<float>{1.0f}));
}

TEST_CASE("Terrain editing: the log gives the edits since a revision, and nothing when it forgot them")
{
    TerrainEditLog log;
    CHECK(log.revision() == 0);
    CHECK(log.since(0)->empty());
    log.add(TerrainMapKind::Heights, {.x = 1, .z = 1, .width = 1, .height = 1});
    log.add(TerrainMapKind::Weights, {.x = 2, .z = 2, .width = 1, .height = 1});
    REQUIRE(log.since(1));
    REQUIRE(log.since(1)->size() == 1);
    CHECK(log.since(1)->front().map == TerrainMapKind::Weights);
    CHECK(log.since(0)->size() == 2);
    for (std::size_t i = 0; i < TerrainEditLog::kMaxEdits; ++i) {
        log.add(TerrainMapKind::Holes, {});
    }
    CHECK_FALSE(log.since(0));
    CHECK(log.since(log.revision() - 1)->size() == 1);
}

TEST_CASE("Terrain editing: the height tree updated over a region is the tree built anew")
{
    TerrainSettings settings;
    settings.size = kSize;
    settings.resolution = kMinTerrainResolution;
    settings.weightResolution = kMinTerrainWeightResolution;
    TerrainData data = makeTerrain(settings, kGround);
    TerrainHeightTree tree = buildTerrainHeightTree(data);
    // Яма на краю двух листьев и горка в углу.
    for (const auto& [region, height] : {
             std::pair{TerrainRegion{.x = 30, .z = 60, .width = 5, .height = 9}, 1.0f},
             std::pair{TerrainRegion{.x = 250, .z = 250, .width = 7, .height = 7}, 40.0f},
         }) {
        REQUIRE(setTerrainHeights(
            data,
            region,
            std::vector<float>(static_cast<std::size_t>(region.width * region.height), height)
        ));
        updateTerrainHeightTree(tree, data, region);
    }
    const TerrainHeightTree rebuilt = buildTerrainHeightTree(data);
    CHECK(tree.ranges == rebuilt.ranges);
    CHECK(tree.errors == rebuilt.errors);
    CHECK(tree.levelErrors == rebuilt.levelErrors);
    CHECK(rebuilt.levelErrors.back() > 0.0f);
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain collider: a ball dropped on it stops at heightAt, a ray gives the height and the layer"
)
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain", hills));
    // Камень в ложбине: горка вокруг удерживает мяч.
    Node3D& dropped = ball({20.0f, 15.0f, 15.7f});
    run(4.0f);
    const Vec3 rest = dropped.worldPosition();
    const std::optional<float> ground = terrain.heightAt(rest.x, rest.z);
    REQUIRE(ground);
    // Мяч касается склона не точно под центром: между высотой под ним и на
    // радиус выше.
    CHECK(rest.y > *ground);
    CHECK(rest.y < *ground + kBallRadius + 0.05f);
    CHECK(rest.y > 2.0f);

    for (const Vec2 at : {Vec2(3.3f, 7.1f), Vec2(41.7f, 12.2f), Vec2(17.0f, 50.4f), Vec2(60.1f, 33.9f)}) {
        CAPTURE(at);
        const std::optional<RaycastHit> hit = physics().raycast({at.x, 50.0f, at.y}, {0.0f, -1.0f, 0.0f}, 100.0f);
        REQUIRE(hit);
        CHECK(hit->point.y == doctest::Approx(*terrain.heightAt(at.x, at.y)).epsilon(0.002));
        CHECK(glm::dot(hit->normal, *terrain.normalAt(at.x, at.y)) > 0.999f);
        CHECK(hit->terrainLayer == (at.y >= kIceFrom ? kIceLayer : kGrassLayer));
        CHECK(hit->terrainLayer == terrain.layerAt(at.x, at.y));
    }
    // Вне ландшафта - ни высоты, ни слоя.
    CHECK_FALSE(terrain.heightAt(-1.0f, 5.0f));
    CHECK(terrain.layerAt(70.0f, 5.0f) == kNoTerrainLayer);
    CHECK(terrain.layerWeightsAt(10.0f, 50.0f) == std::vector<float>{0.0f, 1.0f});
}

TEST_CASE_FIXTURE(Fixture, "Terrain collider: a ball falls through a hole, a filled hole gives back its ground")
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain", [](TerrainData& data) {
        const TerrainRegion hole = samplesAround(40.0f, 20.0f, 2.0f);
        setTerrainHoles(data, hole, std::vector<std::uint8_t>(static_cast<std::size_t>(hole.width * hole.height), 1));
    }));
    CHECK(terrain.holeAt(40.0f, 20.0f));
    CHECK_FALSE(terrain.holeAt(30.0f, 20.0f));
    CHECK_FALSE(physics().raycast({40.0f, 50.0f, 20.0f}, {0.0f, -1.0f, 0.0f}, 100.0f));
    Node3D& falling = ball({40.0f, 10.0f, 20.0f});
    Node3D& resting = ball({30.0f, 10.0f, 20.0f});
    run(2.0f);
    CHECK(falling.worldPosition().y < kGround - 3.0f);
    CHECK(resting.worldPosition().y == doctest::Approx(kGround + kBallRadius).epsilon(0.01));

    // Засыпали из кода - земля под дырой та же, и мяч на ней лежит.
    const TerrainRegion hole = samplesAround(40.0f, 20.0f, 2.0f);
    REQUIRE(terrain.setHoles(hole, std::vector<std::uint8_t>(static_cast<std::size_t>(hole.width * hole.height), 0)));
    CHECK_FALSE(terrain.holeAt(40.0f, 20.0f));
    CHECK(*terrain.heightAt(40.0f, 20.0f) == doctest::Approx(kGround).epsilon(0.001));
    run(kFrame);
    const std::optional<RaycastHit> filled = physics().raycast({40.0f, 50.0f, 20.0f}, {0.0f, -1.0f, 0.0f}, 100.0f);
    REQUIRE(filled);
    CHECK(filled->point.y == doctest::Approx(kGround).epsilon(0.002));
    Node3D& second = ball({40.0f, 10.0f, 20.0f});
    run(2.0f);
    CHECK(second.worldPosition().y == doctest::Approx(kGround + kBallRadius).epsilon(0.01));
}

TEST_CASE_FIXTURE(Fixture, "Terrain collider: setHeights lifts a body resting there in the next steps, not the file")
{
    const ResourceId file = terrainFile("ground.yterrain");
    Terrain& terrain = addTerrain(file);
    Terrain& twin = addTerrain(file, "Twin");
    twin.owner()->getComponent<TerrainCollider>()->setEnabled(false);
    Node3D& crate = box({10.0f, kGround + 0.6f, 10.0f});
    run(3.0f);
    CHECK(crate.worldPosition().y == doctest::Approx(kGround + 0.5f).epsilon(0.01));

    const TerrainRegion raised = samplesAround(10.0f, 10.0f, 3.0f);
    // Поднять можно на меньшее, чем ящик ушёл бы под землю: снизу поверхность
    // высот не выталкивает.
    constexpr float kRaised = kGround + 0.3f;
    REQUIRE(
        terrain.setHeights(raised, std::vector<float>(static_cast<std::size_t>(raised.width * raised.height), kRaised))
    );
    CHECK(*terrain.heightAt(10.0f, 10.0f) == doctest::Approx(kRaised).epsilon(0.001));
    // Копия у компонента: другой ландшафт на том же ресурсе и сам ресурс
    // прежние.
    CHECK(*twin.heightAt(10.0f, 10.0f) == doctest::Approx(kGround).epsilon(0.001));
    const auto* resource = services.resources().find<TerrainData>(file);
    REQUIRE(resource);
    CHECK(terrainHeight(resource->settings, resource->heights[0]) == doctest::Approx(kGround).epsilon(0.001));

    run(1.0f);
    CHECK(crate.worldPosition().y == doctest::Approx(kRaised + 0.5f).epsilon(0.01));
    const std::optional<RaycastHit> hit = physics().raycast({12.0f, 50.0f, 11.0f}, {0.0f, -1.0f, 0.0f}, 100.0f);
    REQUIRE(hit);
    CHECK(hit->point.y == doctest::Approx(kRaised).epsilon(0.002));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain collider: a box holds on a grass slope and slides on ice, ice painted from code too"
)
{
    Terrain& terrain = addTerrain(terrainFile("slope.yterrain", slope));
    const Quat tilt(glm::radians(Vec3(0.0f, 0.0f, kSlopeDegrees)));
    const auto onSlope = [&](float z) {
        const float x = 30.0f;
        const float height = *terrain.heightAt(x, z);

        return &box(Vec3(x, height, z) + tilt * Vec3(0.0f, 0.51f, 0.0f), tilt);
    };
    Node3D* grass = onSlope(16.0f);
    Node3D* ice = onSlope(48.0f);
    Node3D* painted = onSlope(8.0f);
    const Vec3 grassStart = grass->worldPosition();
    const Vec3 iceStart = ice->worldPosition();
    const Vec3 paintedStart = painted->worldPosition();
    run(1.5f);
    CHECK(glm::length(grass->worldPosition() - grassStart) < 0.05f);
    CHECK(glm::length(painted->worldPosition() - paintedStart) < 0.05f);
    CHECK(glm::length(ice->worldPosition() - iceStart) > 0.5f);

    // Лёд под третьим ящиком кистью из кода: он поехал.
    const int texels = kMinTerrainWeightResolution;
    const auto texel = [&](float at) {
        return static_cast<int>(at / kSize * static_cast<float>(texels));
    };
    const TerrainRegion region{.x = texel(26.0f), .z = texel(4.0f), .width = texel(8.0f), .height = texel(8.0f)};
    REQUIRE(terrain.setLayerWeights(
        kIceLayer,
        region,
        std::vector<float>(static_cast<std::size_t>(region.width * region.height), 1.0f)
    ));
    CHECK(terrain.layerAt(30.0f, 8.0f) == kIceLayer);
    const Vec3 paintedNow = painted->worldPosition();
    run(1.5f);
    CHECK(glm::length(painted->worldPosition() - paintedNow) > 0.5f);
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain collider: a ball landing on it hears the layer, a dynamic body gets no terrain shape"
)
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain"));
    Node3D& dropped = ball({20.0f, 8.0f, 50.0f});
    int layer = kNoTerrainLayer - 1;
    RigidBody& body = *dropped.getComponent<RigidBody>();
    body.onCollisionEnter
        .connect(
            body,
            [&](const Collision& collision) {
                layer = collision.otherTerrainLayer;
            }
        )
        .release();
    run(1.5f);
    CHECK(layer == kIceLayer);

    // Ландшафт на динамическом теле: формы нет, мяч проваливается.
    auto& moving = scene.root()->addChild<Node3D>("Moving");
    moving.transform().setPosition({100.0f, 0.0f, 0.0f});
    moving.addComponent<Terrain>().data = terrain.data;
    moving.addComponent<TerrainCollider>();
    moving.addComponent<RigidBody>().setGravityScale(0.0f);
    Node3D& through = ball({120.0f, 8.0f, 20.0f});
    run(1.5f);
    CHECK(through.worldPosition().y < kGround - 3.0f);
}

TEST_CASE_FIXTURE(Fixture, "Terrain rendering: an edit from code writes its region into video memory, not new maps")
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain"));
    auto owned = std::make_unique<test::RecordingDevice>();
    test::RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    auto& camera = scene.root()->addChild<Camera3D>("Eye");
    camera.transform().setPosition({32.0f, 40.0f, 32.0f});
    const auto render = [&] {
        renderer.render(extractFrame(scene, 1.0f));
        renderer.present();
    };
    render();
    device.createdTextures.clear();
    device.writtenRegions.clear();
    const TerrainRegion region = samplesAround(10.0f, 10.0f, 1.0f);
    REQUIRE(
        terrain.setHeights(region, std::vector<float>(static_cast<std::size_t>(region.width * region.height), 9.0f))
    );
    render();
    CHECK(std::ranges::none_of(device.createdTextures, [](const rhi::TextureDesc& desc) {
        return desc.format == rhi::Format::R16;
    }));
    // Высоты и дыры не трогали, но изменённая область высот - ровно своя.
    CHECK(
        std::ranges::count_if(
            device.writtenRegions,
            [&](const rhi::TextureRegion& written) {
                return written.x == region.x && written.y == region.z && written.width == region.width
                       && written.height == region.height;
            }
        )
        == 1
    );
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain from code: the region around a point and its positions dig a crater and paint a spot there, also on a "
    "moved and turned terrain"
)
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain"));
    auto& node = static_cast<Node3D&>(*terrain.owner());
    node.transform().setPosition({100.0f, 0.0f, 50.0f});
    node.transform().setRotation(glm::angleAxis(glm::radians(90.0f), Vec3(0.0f, 1.0f, 0.0f)));
    // Угол в (100, 50), +X ландшафта смотрит в -Z мира, +Z - в +X: точка
    // (110, 30) - в x 20 и z 10 ландшафта, на траве (лёд с z 32).
    const Vec2 centre(110.0f, 30.0f);
    constexpr float kRadius = 3.0f;
    constexpr float kDepth = 1.0f;
    REQUIRE(terrain.heightAt(centre.x, centre.y));
    REQUIRE(terrain.layerAt(centre.x, centre.y) == kGrassLayer);

    const std::optional<TerrainRegion> samples = terrain.heightRegionAround(centre.x, centre.y, kRadius);
    REQUIRE(samples);
    std::vector<float> heights;
    for (int z = samples->z; z < samples->z + samples->height; ++z) {
        for (int x = samples->x; x < samples->x + samples->width; ++x) {
            const std::optional<Vec3> at = terrain.heightSamplePosition(x, z);
            REQUIRE(at);
            CHECK(std::abs(at->x - centre.x) <= kRadius + 0.001f);
            CHECK(std::abs(at->z - centre.y) <= kRadius + 0.001f);
            const float distance = glm::length(Vec2(at->x, at->z) - centre);
            heights.push_back(distance < kRadius ? at->y - kDepth * (1.0f - distance / kRadius) : at->y);
        }
    }
    REQUIRE(terrain.setHeights(*samples, heights));
    CHECK(*terrain.heightAt(centre.x, centre.y) == doctest::Approx(kGround - kDepth).epsilon(0.01));
    CHECK(*terrain.heightAt(centre.x + kRadius + 1.0f, centre.y) == doctest::Approx(kGround).epsilon(0.001));

    constexpr float kSpot = 2.0f;
    const std::optional<TerrainRegion> texels = terrain.weightRegionAround(centre.x, centre.y, kSpot);
    REQUIRE(texels);
    std::vector<float> ice;
    for (int z = texels->z; z < texels->z + texels->height; ++z) {
        for (int x = texels->x; x < texels->x + texels->width; ++x) {
            const std::optional<Vec3> at = terrain.weightTexelPosition(x, z);
            REQUIRE(at);
            CHECK(at->y == doctest::Approx(*terrain.heightAt(at->x, at->z)).epsilon(0.001));
            ice.push_back(glm::length(Vec2(at->x, at->z) - centre) < kSpot ? 1.0f : 0.0f);
        }
    }
    REQUIRE(terrain.setLayerWeights(kIceLayer, *texels, ice));
    CHECK(terrain.layerAt(centre.x, centre.y) == kIceLayer);
    CHECK(terrain.layerAt(centre.x + kSpot + 1.0f, centre.y) == kGrassLayer);

    CHECK_FALSE(terrain.heightRegionAround(0.0f, 0.0f, kRadius));
    CHECK_FALSE(terrain.heightSamplePosition(-1, 0));
    CHECK_FALSE(terrain.weightTexelPosition(kMinTerrainWeightResolution, 0));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain collider: the material for steps and hits is the one of the layer under the point, as in the contacts"
)
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain"));
    const auto* collider = terrain.owner()->getComponent<TerrainCollider>();
    const PhysicsSettings& settings = physicsSettingsOf(services);
    const ResourceId ice = project->resources().id("ice.yphysmat");

    CHECK(colliderMaterial(settings, collider, {10.0f, kGround, kIceFrom + 10.0f}) == ice);
    // Трава без своего материала: материал коллайдера, тут - по умолчанию.
    CHECK(colliderMaterial(settings, collider, {10.0f, kGround, 10.0f}) == settings.materialFor({}));
    CHECK(colliderMaterial(settings, collider) == settings.materialFor({}));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Terrain collider: for sound the ground comes as a coarse grid on the same heights, holes left out, collisions "
    "keep every cell"
)
{
    Terrain& terrain = addTerrain(terrainFile("ground.yterrain", [](TerrainData& data) {
        hills(data);
        // Дыра 4 x 4 м у (20, 20).
        const int samples = terrainSamples(data.settings);
        const float spacing = data.settings.size / static_cast<float>(data.settings.resolution);
        for (int z = 0; z < samples; ++z) {
            for (int x = 0; x < samples; ++x) {
                const Vec2 at = Vec2(static_cast<float>(x), static_cast<float>(z)) * spacing;
                if (std::abs(at.x - 20.0f) < 2.0f && std::abs(at.y - 20.0f) < 2.0f) {
                    data.holes[static_cast<std::size_t>(z * samples + x)] = kTerrainHole;
                }
            }
        }
    }));
    run(kFrame);
    const auto count = [&](float cell) {
        std::size_t triangles = 0;
        bool onGround = true;
        bool overHole = false;
        physics().forEachStaticTriangle(
            kAllLayers,
            [&](const StaticTriangle& triangle) {
                ++triangles;
                for (const Vec3& corner : triangle.vertices) {
                    const auto height = terrain.heightAt(corner.x, corner.z);
                    onGround = onGround && height && std::abs(*height - corner.y) < 0.01f;
                }
                const Vec3 middle = (triangle.vertices[0] + triangle.vertices[1] + triangle.vertices[2]) / 3.0f;
                overHole = overHole || (std::abs(middle.x - 20.0f) < 1.0f && std::abs(middle.z - 20.0f) < 1.0f);
            },
            cell
        );
        CHECK(onGround);
        CHECK_FALSE(overHole);

        return triangles;
    };
    // Ландшафт 64 м: с шагом 4 м - 16 x 16 клеток по два треугольника без
    // клеток дыры, без шага - все 256 x 256.
    const std::size_t coarse = count(4.0f);
    CHECK(coarse <= 16u * 16u * 2u);
    CHECK(coarse >= 16u * 16u * 2u - 4u * 2u);
    CHECK(count(0.0f) > 256u * 256u);
}
