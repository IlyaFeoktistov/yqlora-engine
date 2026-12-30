#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/FoliageEditing.hpp>
#include <yqlora/editor/ImpostorBaking.hpp>
#include <yqlora/editor/Picking.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/ResourceInspection.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/foliage/FoliageFile.hpp>
#include <yqlora/import/TerrainFileWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/model/ModelData.hpp>
#include <yqlora/platform/Files.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/terrain/Terrain.hpp>
#include <yqlora/terrain/TerrainData.hpp>

#include <nlohmann/json.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

constexpr float kSize = 64.0f;
constexpr float kGround = 10.0f;
// С этого x (метры) земля круто поднимается.
constexpr float kRampStart = 40.0f;
constexpr float kRampRise = 2.0f;
// Верх коробки над ровной землёй.
constexpr float kBoxTop = 12.0f;

// Проект с префабом дерева, ландшафтом (ровно на kGround, у x > kRampStart -
// крутой подъём), коробкой-мешем с верхом kBoxTop над серединой (16, 16) и
// узлом Forest с Foliage файла forest.yfoliage (два вида дерева); узел выбран.
struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("foliage_editing"), "Game", serializer, error);
        REQUIRE_MESSAGE(created, error);
        directory = created->directory();
        REQUIRE(session.open(*Project::open(directory, registry)));
        ResourceDatabase& database = session.project()->resources();

        Scene prefab{services};
        prefab.createRoot<Node3D>("Tree").addComponent<MeshRenderer>().setMesh(ResourceRef{builtin::kCubeMesh});
        REQUIRE(writeJsonFile(directory / "tree.yprefab", nlohmann::json::parse(serializer.toJson(prefab))));
        tree = database.add("tree.yprefab");

        TerrainSettings settings;
        settings.size = kSize;
        settings.resolution = kMinTerrainResolution;
        settings.weightResolution = kMinTerrainWeightResolution;
        settings.minHeight = 0.0f;
        settings.maxHeight = 100.0f;
        TerrainData ground = makeTerrain(settings, kGround);
        const int samples = terrainSamples(settings);
        for (int z = 0; z < samples; ++z) {
            for (int x = 0; x < samples; ++x) {
                const float metres = static_cast<float>(x) * kSize / static_cast<float>(settings.resolution);
                const float height = kGround + std::max(0.0f, metres - kRampStart) * kRampRise;
                ground.heights[static_cast<std::size_t>(z * samples + x)] = terrainHeightValue(settings, height);
            }
        }
        REQUIRE(TerrainFileWriter().write(directory / "ground.yterrain", ground));
        Scene& scene = session.scene();
        auto& land = scene.root()->addChild<Node3D>("Ground");
        terrain = &land.addComponent<Terrain>();
        terrain->data = {database.add("ground.yterrain")};

        REQUIRE(session.resources().get<MeshData>(builtin::kCubeMesh).data);
        auto& box = scene.root()->addChild<Node3D>("Box");
        box.addComponent<MeshRenderer>().setMesh(ResourceRef{builtin::kCubeMesh});
        box.transform().setPosition(Vec3(16.0f, kBoxTop - 1.0f, 16.0f));
        box.transform().setScale(Vec3(8.0f, 2.0f, 8.0f));

        FoliageData data;
        data.kinds = {{.prefab = {tree}}, {.prefab = {tree}, .castShadows = false}};
        REQUIRE(writeFoliageFile(directory / "forest.yfoliage", data));
        forest = database.add("forest.yfoliage");
        auto& node = scene.root()->addChild<Node3D>("Forest");
        foliage = &node.addComponent<Foliage>();
        foliage->data = {forest};
        scene.updateTransforms();
        session.selection().select(node.id());
        REQUIRE(editing().target() == foliage);
    }

    FoliageEditing& editing()
    {
        return session.foliageEditing();
    }

    // Поверхность под точкой (x, z) - луч сверху.
    SurfaceHit surfaceAt(float x, float z)
    {
        const auto hit = editing().surfaceUnder(Ray{Vec3(x, 100.0f, z), Vec3(0.0f, -1.0f, 0.0f)});
        REQUIRE(hit);

        return *hit;
    }

    // Штрих в (x, z) из frames мазков.
    void stroke(float x, float z, int frames = 10)
    {
        const SurfaceHit hit = surfaceAt(x, z);
        REQUIRE(editing().beginStroke(hit));
        for (int frame = 1; frame < frames; ++frame) {
            editing().continueStroke(hit);
        }
        editing().endStroke();
    }

    const FoliageData& cached()
    {
        const auto* data = session.resources().find<FoliageData>(forest);
        REQUIRE(data);

        return *data;
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::filesystem::path directory;
    ResourceId tree = 0;
    ResourceId forest = 0;
    Terrain* terrain = nullptr;
    Foliage* foliage = nullptr;
};

} // namespace

TEST_CASE("Foliage editing: a change of a stroke is applied and reverted back to the same instances")
{
    const std::vector<FoliageInstance> before = {
        {.position = Vec3(0.0f)},
        {.position = Vec3(1.0f)},
        {.position = Vec3(2.0f)},
        {.position = Vec3(3.0f)},
    };
    std::vector<FoliageInstance> after = {before[0], before[2], {.position = Vec3(9.0f), .kind = 1}};
    const FoliageChange change = foliageChange(7, before, after);
    CHECK(change.removed.size() == 2);
    CHECK(change.added.size() == 1);
    std::vector<FoliageInstance> instances = before;
    applyFoliageChange(instances, change, true);
    CHECK(instances == after);
    applyFoliageChange(instances, change, false);
    CHECK(instances == before);
}

TEST_CASE("Foliage editing: instances follow their kinds, a removed kind takes its instances away")
{
    const FoliageKind oak{.prefab = {1}};
    const FoliageKind pine{.prefab = {2}};
    const FoliageKind rock{.prefab = {3}};
    FoliageData data;
    data.kinds = {oak, pine, rock};
    data.instances = {{.kind = 0}, {.kind = 1}, {.kind = 2}, {.kind = 1}};

    remapFoliageKinds(data, {rock, pine});
    REQUIRE(data.instances.size() == 3);
    CHECK(data.instances[0].kind == 1);
    CHECK(data.instances[1].kind == 0);
    CHECK(data.instances[2].kind == 1);

    // Изменённый на месте вид оставляет себе экземпляры.
    FoliageKind farRock = rock;
    farRock.maxDistance = 500.0f;
    remapFoliageKinds(data, {farRock, pine});
    CHECK(data.instances.size() == 3);
    CHECK(data.instances[1].kind == 0);
}

TEST_CASE_FIXTURE(Fixture, "Foliage editing: painted instances stand on the surface up to the density, apart")
{
    editing().brush = {.radius = 4.0f, .density = 20.0f, .spacing = 1.0f, .kind = 1};
    stroke(24.0f, 40.0f);
    const FoliageData& data = cached();
    const auto wanted = static_cast<std::size_t>(std::lround(20.0f * glm::pi<float>() * 16.0f / kFoliageDensityArea));
    REQUIRE(data.instances.size() == wanted);
    for (std::size_t i = 0; i < data.instances.size(); ++i) {
        const FoliageInstance& instance = data.instances[i];
        CHECK(instance.kind == 1);
        CHECK(instance.position.y == doctest::Approx(kGround).epsilon(0.001));
        CHECK(glm::distance(Vec2(instance.position.x, instance.position.z), Vec2(24.0f, 40.0f)) < 4.0f);
        CHECK(instance.scale >= 0.8f);
        CHECK(instance.scale <= 1.2f);
        for (std::size_t j = i + 1; j < data.instances.size(); ++j) {
            CHECK(glm::distance(instance.position, data.instances[j].position) >= 1.0f);
        }
    }
    // Ещё штрих на том же месте - не гуще.
    stroke(24.0f, 40.0f);
    CHECK(cached().instances.size() == wanted);
}

TEST_CASE_FIXTURE(Fixture, "Foliage editing: the brush plants on any surface and keeps its slope and height limits")
{
    editing().brush = {.radius = 3.0f, .density = 30.0f, .spacing = 0.5f};
    stroke(16.0f, 16.0f);
    REQUIRE_FALSE(cached().instances.empty());
    for (const FoliageInstance& instance : cached().instances) {
        CHECK(instance.position.y == doctest::Approx(kBoxTop).epsilon(0.001));
    }
    const std::size_t onBox = cached().instances.size();

    // Не выше 11 м: на коробке (12 м) больше не встают.
    editing().brush.radius = 6.0f;
    editing().brush.byHeight = true;
    editing().brush.minHeight = 0.0f;
    editing().brush.maxHeight = 11.0f;
    stroke(16.0f, 16.0f);
    for (std::size_t i = onBox; i < cached().instances.size(); ++i) {
        CHECK(cached().instances[i].position.y == doctest::Approx(kGround).epsilon(0.001));
    }

    // Склон круче 60 градусов, предел - 30: ничего не встаёт.
    const std::size_t before = cached().instances.size();
    editing().brush = {.radius = 4.0f, .density = 30.0f, .bySlope = true, .maxSlope = 30.0f};
    const SurfaceHit ramp = surfaceAt(52.0f, 32.0f);
    REQUIRE(editing().beginStroke(ramp));
    CHECK_FALSE(editing().endStroke());
    CHECK(cached().instances.size() == before);

    // Без предела на склоне встают, и по нормали - с выравниванием.
    editing().brush = {.radius = 4.0f, .density = 30.0f, .alignToNormal = true};
    stroke(52.0f, 32.0f);
    REQUIRE(cached().instances.size() > before);
    const FoliageInstance& tilted = cached().instances.back();
    const Vec3 up = tilted.rotation * Vec3(0.0f, 1.0f, 0.0f);
    CHECK(glm::degrees(std::acos(up.y)) == doctest::Approx(glm::degrees(std::atan(kRampRise))).epsilon(0.02));
}

TEST_CASE_FIXTURE(Fixture, "Foliage editing: a stroke is one undo step, written to the file, erasing keeps other kinds")
{
    editing().brush = {.radius = 4.0f, .density = 20.0f, .spacing = 1.0f, .kind = 0};
    stroke(24.0f, 40.0f);
    editing().brush.kind = 1;
    stroke(24.0f, 40.0f);
    const std::size_t painted = cached().instances.size();
    REQUIRE(painted > 0);
    CHECK(foliage->instances().size() == painted);

    std::string error;
    const std::optional<std::string> bytes = platform::readFile(directory / "forest.yfoliage");
    REQUIRE(bytes);
    const auto file = foliageFromBytes(
        std::span(reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()),
        error
    );
    REQUIRE(file);
    CHECK(*file == cached());

    editing().tool = FoliageTool::Erase;
    editing().brush.kind = 0;
    stroke(24.0f, 40.0f, 1);
    for (const FoliageInstance& instance : cached().instances) {
        CHECK(instance.kind == 1);
    }
    const std::size_t kept = cached().instances.size();
    CHECK(kept < painted);

    REQUIRE(session.undo());
    CHECK(cached().instances.size() == painted);
    REQUIRE(session.undo());
    CHECK(cached().instances.size() == painted - kept);
    REQUIRE(session.redo());
    CHECK(cached().instances.size() == painted);
}

TEST_CASE_FIXTURE(Fixture, "Foliage editing: a new kind turns on impostors for the models of its prefab")
{
    test::GltfBuilder gltf;
    const int positions = gltf.positions({-1, 0, 0, 1, 0, 0, 0, 2, 0});
    gltf.json["meshes"] = {{{"name", "Pine"}, {"primitives", {{{"attributes", {{"POSITION", positions}}}}}}}};
    gltf.json["nodes"] = {{{"name", "Pine"}, {"mesh", 0}}};
    gltf.writeGltf(directory / "pine.gltf");
    const ResourceId pine = session.project()->resources().add("pine.gltf");
    REQUIRE(session.resources().get<ModelData>(pine).data);
    CHECK_FALSE(readImpostorSetting(importSettingsOf(session, pine)));

    std::vector<FoliageKind> kinds = cached().kinds;
    kinds.push_back({.prefab = {pine}});
    REQUIRE(editing().changeKinds(forest, kinds));
    session.resourceEditing().finish();
    CHECK(readImpostorSetting(importSettingsOf(session, pine)));
    CHECK(cached().kinds.size() == 3);
}

TEST_CASE_FIXTURE(Fixture, "Foliage editing: Create > Foliage makes a node with a new empty file, selected")
{
    Node3D* node = createFoliage(session);
    REQUIRE(node);
    const auto* created = node->getComponent<Foliage>();
    REQUIRE(created);
    CHECK(created->data.id != forest);
    CHECK(session.selectedNode() == node);
    const auto path = session.project()->resources().path(created->data.id);
    REQUIRE(path);
    CHECK(path->extension() == kFoliageFileExtension);
    REQUIRE(session.undo());
}
