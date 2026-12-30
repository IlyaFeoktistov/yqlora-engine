#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/foliage/Foliage.hpp>
#include <yqlora/foliage/FoliageFile.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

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
    std::ifstream stream(directory / "forest.yfoliage", std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    const auto file = foliageFromBytes(bytes, error);
    REQUIRE(file);
    CHECK(file->instances.size() == 9);
    foliage->resetChanges();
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
