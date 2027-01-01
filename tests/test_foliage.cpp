#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/foliage/FoliageFile.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/resource/ResourceReferences.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/terrain/TerrainData.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <set>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

// Проект с префабом дерева (куб над корнем) и узлом Foliage в сцене.
struct FoliageFixture {
    FoliageFixture()
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        services.setProject(&*project);
        Scene prefab{services};
        auto& root = prefab.createRoot<Node3D>("Tree");
        auto& trunk = root.addChild<Node3D>("Trunk");
        trunk.transform().setPosition(Vec3(0.0f, 0.5f, 0.0f));
        trunk.addComponent<MeshRenderer>().setMesh(ResourceRef{builtin::kCubeMesh});
        trunk.addComponent<BoxCollider>();
        REQUIRE(writeJsonFile(directory / "tree.yprefab", nlohmann::json::parse(serializer.toJson(prefab))));
        tree = project->resources().add("tree.yprefab");
        REQUIRE(tree != 0);
        auto& node = scene.createRoot<Node3D>("Forest");
        foliage = &node.addComponent<Foliage>();
    }

    // Файл экземпляров forest.yfoliage, поставленный в Foliage.
    void write(const FoliageData& data)
    {
        REQUIRE(writeFoliageFile(directory / "forest.yfoliage", data));
        ResourceId id = project->resources().id("forest.yfoliage");
        if (id == 0) {
            id = project->resources().add("forest.yfoliage");
        } else {
            REQUIRE(services.resources().reload(id));
        }
        foliage->data = {id};
        scene.updateTransforms();
    }

    std::vector<DrawItem> draws(float distance)
    {
        FrameData frame;
        FrameMaterials materials(services.resources(), frame);
        const Vec3 eye(0.0f, 2.0f, distance);
        const CameraData camera{
            .view = glm::lookAt(eye, Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
            .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 5000.0f),
            .position = eye,
        };
        extractFoliage(scene, materials, &camera, 1.0f, frame);

        return frame.drawItems;
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    fs::path directory = test::freshDirectory("foliage");
    std::optional<Project> project;
    Scene scene{services};
    Foliage* foliage = nullptr;
    ResourceId tree = 0;
};

// Сетка side x side экземпляров вида kind с шагом step.
std::vector<FoliageInstance> grid(int side, float step, std::uint32_t kind = 0)
{
    std::vector<FoliageInstance> instances;
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            instances.push_back(
                {.position = Vec3(static_cast<float>(x) * step, 0.0f, static_cast<float>(-z) * step), .kind = kind}
            );
        }
    }

    return instances;
}

} // namespace

TEST_CASE("Foliage: the file keeps kinds and instances, a broken one is refused")
{
    FoliageData data;
    data.kinds = {{.prefab = {42}, .castShadows = false, .maxDistance = 300.0f, .lodBias = 1}, {.prefab = {7}}};
    data.instances = {
        {.position = Vec3(1.0f, 2.0f, 3.0f),
         .rotation = glm::angleAxis(0.5f, Vec3(0.0f, 1.0f, 0.0f)),
         .scale = 1.5f,
         .kind = 1},
        {.position = Vec3(-4.0f, 0.0f, 9.0f)},
    };
    std::string error;
    const auto back = foliageFromBytes(foliageFileBytes(data), error);
    REQUIRE(back);
    CHECK(*back == data);

    std::vector<std::uint8_t> cut = foliageFileBytes(data);
    cut.resize(cut.size() - 3);
    CHECK_FALSE(foliageFromBytes(cut, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE_FIXTURE(FoliageFixture, "Foliage: add, remove and removeInRadius change the copy of the game, not the file")
{
    FoliageData data{.kinds = {{.prefab = {tree}}}, .instances = grid(3, 2.0f)};
    write(data);
    REQUIRE(foliage->instances().size() == 9);
    const std::uint64_t before = foliage->revision();

    CHECK_FALSE(foliage->add({.kind = 5}));
    const auto added = foliage->add({.position = Vec3(100.0f, 0.0f, 0.0f)});
    REQUIRE(added);
    CHECK(*added == 9);
    CHECK(foliage->revision() != before);
    CHECK(foliage->remove(0));
    CHECK_FALSE(foliage->remove(100));
    CHECK(foliage->instances().size() == 9);
    // Вокруг (2, 0, -2) в радиусе 2.5 - сам он и четыре соседа по сторонам.
    CHECK(foliage->removeInRadius(Vec3(2.0f, 0.0f, -2.0f), 2.5f) == 5);
    CHECK(foliage->instances().size() == 4);

    std::string error;
    std::vector<std::uint8_t> bytes;
    {
        // Файл закрывается до следующей записи: Windows не заменяет открытый файл.
        std::ifstream stream(directory / "forest.yfoliage", std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
    }
    const auto file = foliageFromBytes(bytes, error);
    REQUIRE(file);
    CHECK(file->instances.size() == 9);
    foliage->resetChanges();
    CHECK(foliage->instances().size() == 9);

    // Только один вид: кусты вокруг остаются.
    data.kinds.push_back({.prefab = {tree}});
    data.instances.push_back({.position = Vec3(2.0f, 0.0f, -2.0f), .kind = 1});
    write(data);
    CHECK(foliage->removeInRadius(Vec3(2.0f, 0.0f, -2.0f), 2.5f, 1) == 1);
    CHECK(foliage->instances().size() == 9);
}

TEST_CASE_FIXTURE(FoliageFixture, "Foliage: 10000 trees of one kind draw as one instanced item per level and material")
{
    write({.kinds = {{.prefab = {tree}}}, .instances = grid(100, 3.0f)});
    // Издалека все экземпляры на одном уровне: элемент видов и элемент теней.
    const std::vector<DrawItem> items = draws(2000.0f);
    const auto views = std::ranges::count_if(items, [](const DrawItem& item) {
        return !item.shadowOnly;
    });
    CHECK(views >= 1);
    std::size_t viewInstances = 0;
    std::size_t shadowInstances = 0;
    for (const DrawItem& item : items) {
        REQUIRE(item.instances);
        CHECK(item.frameInstances);
        CHECK(item.meshId == builtin::kCubeMesh);
        (item.shadowOnly ? shadowInstances : viewInstances) += item.instances->size();
    }
    // Каждый экземпляр - на одном уровне или (в полосе растворения) на двух.
    CHECK(viewInstances >= 10000);
    CHECK(viewInstances <= 20000);
    CHECK(shadowInstances >= 10000);
    // Уровней у куба нет: ровно один элемент видов и один теней.
    CHECK(items.size() == 2);
}

TEST_CASE_FIXTURE(
    FoliageFixture,
    "Foliage: instances stand where they are placed, rotated and scaled, and fade out beyond maxDistance"
)
{
    FoliageData data{.kinds = {{.prefab = {tree}, .maxDistance = 50.0f}}};
    data.instances = {
        {.position = Vec3(10.0f, 0.0f, 0.0f),
         .rotation = glm::angleAxis(glm::half_pi<float>(), Vec3(0.0f, 1.0f, 0.0f)),
         .scale = 2.0f},
        {.position = Vec3(0.0f, 0.0f, -500.0f)},
    };
    write(data);
    dynamic_cast<Node3D*>(scene.root())->transform().setPosition(Vec3(0.0f, 5.0f, 0.0f));
    scene.updateTransforms();
    std::vector<DrawItem> items = draws(20.0f);
    const auto view = std::ranges::find_if(items, [](const DrawItem& item) {
        return !item.shadowOnly;
    });
    REQUIRE(view != items.end());
    // Дальний - дальше maxDistance от камеры: не рисуется.
    REQUIRE(view->instances->size() == 1);
    const MeshInstance& instance = view->instances->front();
    const Mat4 world = glm::transpose(
        Mat4(instance.rows[0], instance.rows[1], instance.rows[2], Vec4(0.0f, 0.0f, 0.0f, 1.0f))
    );
    // Куб префаба - на полметра над корнем; корень - в узле и на месте экземпляра, вдвое больше.
    const Vec3 center = Vec3(world * Vec4(0.0f, 0.0f, 0.0f, 1.0f));
    CHECK(center.x == doctest::Approx(10.0f));
    CHECK(center.y == doctest::Approx(5.0f + 1.0f));
    CHECK(glm::length(Vec3(world[0])) == doctest::Approx(2.0f));
    CHECK(view->bounds.min.y == doctest::Approx(5.0f));
}

TEST_CASE("Package references: a terrain names its layers and detail meshes, a layer its textures, foliage its prefabs")
{
    ResourceReferences references;
    addEngineResourceReferences(references);
    const auto found = [&](std::string_view kind, const void* data) {
        const ReferenceFinder finder = references.find(kind);
        REQUIRE(finder);
        test::EngineRegistry registry;
        ResourceCache cache;
        const ResourceDatabase database;
        std::vector<ResourceId> ids;
        finder(data, {cache, database, registry}, ids);
        std::ranges::sort(ids);

        return ids;
    };
    TerrainData terrain;
    terrain.settings.layers = {{11}, {12}};
    terrain.settings.details = {{.mesh = {21}, .material = {22}}};
    CHECK(found(kinds::kTerrain, &terrain) == std::vector<ResourceId>{11, 12, 21, 22});
    const TerrainLayerData layer{.albedo = {31}, .normal = {32}, .mask = {33}, .physicsMaterial = {34}};
    CHECK(found(kinds::kTerrainLayer, &layer) == std::vector<ResourceId>{31, 32, 33, 34});
    const FoliageData foliage{.kinds = {{.prefab = {41}}, {.prefab = {42}}}};
    CHECK(found(kinds::kFoliage, &foliage) == std::vector<ResourceId>{41, 42});
}

TEST_CASE_FIXTURE(
    FoliageFixture,
    "Foliage: a ray hits an instance and names it, a removed one loses its collider, one body per cell"
)
{
    // Сетка 40 x 40 с шагом 2 м - несколько ячеек.
    write({.kinds = {{.prefab = {tree}}}, .instances = grid(40, 2.0f)});
    PhysicsWorld* world = scene.system<PhysicsWorld>();
    REQUIRE(world);
    const auto down = [&](float x, float z) {
        return world->raycast(Vec3(x, 10.0f, z), Vec3(0.0f, -1.0f, 0.0f), 20.0f);
    };
    // Экземпляр (3, 5) сетки - номер 5 * 40 + 3, его куб - от 0 до 1 м над землёй.
    const std::size_t index = 5 * 40 + 3;
    const auto hit = down(6.0f, -10.0f);
    REQUIRE(hit);
    CHECK(hit->point.y == doctest::Approx(1.0f));
    CHECK(hit->instance == static_cast<int>(index));
    CHECK(foliage->instanceAt(*hit) == index);
    // Между деревьями - мимо.
    CHECK_FALSE(down(7.0f, -11.0f));
    // Ячеек столько, сколько разных клеток kFoliageCell заняли экземпляры.
    std::set<std::pair<int, int>> occupied;
    for (const FoliageInstance& instance : foliage->instances()) {
        occupied.insert({
            static_cast<int>(std::floor(instance.position.x / kFoliageCell)),
            static_cast<int>(std::floor(instance.position.z / kFoliageCell)),
        });
    }
    const std::size_t cells = occupied.size();
    CHECK(cells > 1);
    CHECK(world->bodyCount() == cells);

    // Убрали дерево до него: номер сдвинулся, тела те же.
    REQUIRE(foliage->remove(0));
    const auto shifted = down(6.0f, -10.0f);
    REQUIRE(shifted);
    CHECK(foliage->instanceAt(*shifted) == index - 1);
    // Убрали его само - в следующем запросе коллайдера нет.
    REQUIRE(foliage->remove(index - 1));
    CHECK_FALSE(down(6.0f, -10.0f));
    CHECK(world->bodyCount() == cells);
}
