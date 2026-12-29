#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/LogSubscription.hpp>
#include <yqlora/editor/PropertyValues.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/MeshCollider.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameMaterials.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RuntimeMeshes.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    // Узел с рендерером, который рисует меш из кода.
    MeshRenderer& drawn(const std::string& name, ResourceRef mesh)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        auto& renderer = node.addComponent<MeshRenderer>();
        renderer.setRuntimeMesh(mesh, "Test");

        return renderer;
    }

    std::vector<DrawItem> draws()
    {
        scene.updateTransforms();
        FrameData frame;
        FrameMaterials materials(services.resources(), frame);
        extractDrawItems(scene, materials, nullptr, 1.0f, frame);

        return frame.drawItems;
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            scene.advance(kFrame);
        }
    }

    PhysicsWorld& world()
    {
        return *scene.system<PhysicsWorld>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

// Плита 1 x 1 x 1, сдвинутая на offset по Y.
MeshData slab(float offset = 0.0f)
{
    MeshData mesh = makeCube();
    for (Vertex& vertex : mesh.vertices) {
        vertex.position.y += offset;
    }
    mesh.bounds = computeBounds(mesh.vertices);

    return mesh;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Runtime meshes: drawn instead of the mesh property, in their own ID range")
{
    const ResourceRef mesh = addRuntimeMesh(services, slab());
    CHECK(isRuntimeResource(mesh.id));
    CHECK(isRuntimeResource(kFirstRuntimeId));
    CHECK_FALSE(isRuntimeResource(kFirstRuntimeId - 1));
    MeshRenderer& renderer = drawn("Block", mesh);
    renderer.setMesh({builtin::kSphereMesh});
    CHECK(renderer.drawnMesh() == mesh);
    CHECK(renderer.runtimeMeshOwner() == "Test");

    const auto items = draws();
    REQUIRE(items.size() == 1);
    CHECK(items[0].meshId == mesh.id);

    // Инспектор показывает поле mesh только для чтения, с тем, кто его задал.
    const auto properties = registry.properties(*registry.find<MeshRenderer>());
    const auto meshProperty = std::ranges::find(properties, std::string(kMeshProperty), &Property::name);
    REQUIRE(meshProperty != properties.end());
    CHECK(editor::propertyLockedBy(renderer, **meshProperty) == "Test");
    CHECK(editor::propertyLockedBy(renderer, *properties.back()).empty());

    renderer.setRuntimeMesh({}, "Test");
    CHECK(editor::propertyLockedBy(renderer, **meshProperty).empty());
    CHECK(renderer.drawnMesh().id == builtin::kSphereMesh);
    CHECK(renderer.runtimeMeshOwner().empty());
}

TEST_CASE_FIXTURE(Fixture, "Runtime meshes: an update is one new revision, a removed mesh draws nothing")
{
    const ResourceRef mesh = addRuntimeMesh(services, slab());
    drawn("Block", mesh);
    const std::uint64_t before = draws().at(0).meshRevision;
    CHECK(draws().at(0).meshRevision == before);

    REQUIRE(updateRuntimeMesh(services, mesh, slab(1.0f)));
    const std::uint64_t after = draws().at(0).meshRevision;
    CHECK(after != before);
    CHECK(draws().at(0).meshRevision == after);
    CHECK(draws().at(0).mesh->bounds.max.y == doctest::Approx(1.5f));

    CHECK(removeRuntimeMesh(services, mesh));
    CHECK(draws().empty());
    CHECK_FALSE(updateRuntimeMesh(services, mesh, slab()));
    CHECK_FALSE(removeRuntimeMesh(services, mesh));
    // Не меш из кода не меняется и не удаляется этими вызовами.
    CHECK_FALSE(updateRuntimeMesh(services, {builtin::kCubeMesh}, slab()));
    CHECK_FALSE(removeRuntimeMesh(services, {builtin::kCubeMesh}));
}

TEST_CASE_FIXTURE(Fixture, "Runtime meshes: a scene is saved without the runtime mesh of a renderer")
{
    const ResourceRef mesh = addRuntimeMesh(services, slab());
    MeshRenderer& renderer = drawn("Block", mesh);
    renderer.setMesh({builtin::kCubeMesh});
    const SceneSerializer serializer{registry};
    const std::string json = serializer.toJson(scene);
    CHECK(json.find(std::to_string(mesh.id)) == std::string::npos);

    Scene copy{services};
    REQUIRE(serializer.fromJson(copy, json));
    const auto* loaded = copy.root()->children().front()->getComponent<MeshRenderer>();
    REQUIRE(loaded);
    CHECK(loaded->runtimeMesh().id == 0);
    CHECK(loaded->drawnMesh().id == builtin::kCubeMesh);
}

TEST_CASE_FIXTURE(Fixture, "Runtime meshes: a project gives new IDs below the runtime range")
{
    const auto root = test::freshDirectory("runtime_ids");
    ResourceDatabase database;
    // Без scan база не знает папки проекта и писала бы .meta в текущую папку.
    database.scan(root);
    for (int i = 0; i < 20; ++i) {
        const auto file = root / ("file" + std::to_string(i) + ".txt");
        std::ofstream(file) << i;
        const ResourceId id = database.add(file.filename());
        CHECK(id != 0);
        CHECK_FALSE(isRuntimeResource(id));
    }
    // Смена проекта меши из кода не забывает.
    const ResourceRef mesh = addRuntimeMesh(services, slab());
    services.resources().setProject(nullptr);
    CHECK(services.resources().find<MeshData>(mesh.id) != nullptr);
}

TEST_CASE_FIXTURE(Fixture, "MeshCollider: Renderer collides with the runtime mesh and follows its update")
{
    const ResourceRef mesh = addRuntimeMesh(services, slab());
    MeshRenderer& floor = drawn("Floor", mesh);
    auto& floorNode = static_cast<Node3D&>(*floor.owner());
    floorNode.transform().setScale({20.0f, 1.0f, 20.0f});
    auto& collider = floorNode.addComponent<MeshCollider>();
    collider.setSource(MeshSource::Renderer);
    PhysicsWorldAccess::flush(world());
    const std::uint64_t cooked = PhysicsWorldAccess::meshShapesCooked(world());

    auto& box = scene.root()->addChild<Node3D>("Box");
    box.transform().setPosition({0.0f, 3.0f, 0.0f});
    box.addComponent<RigidBody>().setInterpolation(false);
    box.addComponent<BoxCollider>();
    run(2.0f);
    // Верх плиты на 0.5, ящик со стороной 1 лежит на ней.
    CHECK(box.worldPosition().y == doctest::Approx(1.0f).epsilon(0.05));

    // Плита поднялась на 2 м: со следующего шага её верх на 2.5, форма
    // приготовлена один раз.
    REQUIRE(updateRuntimeMesh(services, mesh, slab(2.0f)));
    scene.advance(kFrame);
    scene.advance(kFrame);
    const auto raised = world().raycast({0.0f, 10.0f, 5.0f}, {0.0f, -1.0f, 0.0f}, 20.0f);
    REQUIRE(raised);
    CHECK(raised->point.y == doctest::Approx(2.5f).epsilon(0.01));
    CHECK(PhysicsWorldAccess::meshShapesCooked(world()) == cooked + 1);

    // Рендерер сменил меш из кода на другой: коллайдер следует.
    const ResourceRef lower = addRuntimeMesh(services, slab(-1.0f));
    floor.setRuntimeMesh(lower, "Test");
    PhysicsWorldAccess::flush(world());
    const auto hit = world().raycast({0.0f, 10.0f, 5.0f}, {0.0f, -1.0f, 0.0f}, 20.0f);
    REQUIRE(hit);
    CHECK(hit->point.y == doctest::Approx(-0.5f).epsilon(0.01));
}

TEST_CASE_FIXTURE(Fixture, "MeshCollider: Renderer without a MeshRenderer says so once")
{
    int warnings = 0;
    const log::Subscription subscription = log::subscribe([&](log::Level level, std::string_view message) {
        if (level == log::Level::Warning && message.find("no MeshRenderer") != std::string_view::npos) {
            ++warnings;
        }
    });
    auto& node = scene.root()->addChild<Node3D>("Lonely");
    node.addComponent<MeshCollider>().setSource(MeshSource::Renderer);
    run(0.2f);
    node.getComponent<MeshCollider>()->setCenter({0.0f, 1.0f, 0.0f});
    run(0.2f);
    CHECK(warnings == 1);
}
