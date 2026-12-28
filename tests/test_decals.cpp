#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/DecalEditing.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/SceneEditing.hpp>
#include <yqlora/editor/ShapeGizmoLines.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/material/MaterialFile.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/Decal.hpp>
#include <yqlora/render/DecalListCache.hpp>
#include <yqlora/render/DecalSystem.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <memory>
#include <optional>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

// Проект с материалом декали dirt.ymat (встроенный шейдер Decal) и сцена с
// кубом в начале координат.
struct DecalFixture {
    DecalFixture()
        : directory(test::freshDirectory("decals"))
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        REQUIRE(writeMaterialFile(directory / "dirt.ymat", {.shader = builtin::kDecalShader}));
        dirt = project->resources().add("dirt.ymat");
        addImportLoaders(services.resources());
        services.setProject(&*project);
        scene = std::make_unique<Scene>(services);
        root = &scene->createRoot<Node3D>("Root");
        cube = &root->addChild<Node3D>("Cube");
        cube->addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    }

    ~DecalFixture()
    {
        scene.reset();
        services.setProject(nullptr);
    }

    DecalSystem& decals() const
    {
        DecalSystem* system = scene->system<DecalSystem>();
        REQUIRE(system);

        return *system;
    }

    fs::path directory;
    test::EngineRegistry registry;
    std::optional<Project> project;
    Input input;
    EngineServices services{input, registry};
    ResourceId dirt = 0;
    std::unique_ptr<Scene> scene;
    Node3D* root = nullptr;
    Node3D* cube = nullptr;
};

// Середина коробки декали в мире.
Vec3 centerOf(const DecalData& decal)
{
    return Vec3(glm::inverse(decal.worldToDecal)[3]);
}

} // namespace

TEST_CASE(
    "Decals: a decal with a decal material lies only on the meshes its box touches, a surface material is no decal"
)
{
    const fs::path directory = test::freshDirectory("materials_decals");
    test::EngineRegistry registry;
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    REQUIRE(writeMaterialFile(directory / "dirt.ymat", {.shader = builtin::kDecalShader}));
    const ResourceId dirt = project->resources().add("dirt.ymat");
    Input input;
    EngineServices services{input, registry};
    addImportLoaders(services.resources());
    services.setProject(&*project);

    Scene scene{services};
    auto& root = scene.createRoot<Node3D>("Root");
    for (const float x : {0.0f, 5.0f}) {
        auto& cube = root.addChild<Node3D>("Cube");
        cube.transform().setPosition({x, 0.0f, 0.0f});
        cube.addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    }
    auto& decal = root.addChild<Node3D>("Decal").addComponent<Decal>();
    decal.size = Vec3(2.0f);
    decal.material = {dirt};

    FrameData frame = extractFrame(scene, 1.0f);
    REQUIRE(frame.decals.size() == 1);
    CHECK(frame.materials[frame.decals[0].material].id == dirt);
    REQUIRE(frame.drawItems.size() == 2);
    const auto decalsOn = [&](float x) {
        for (const DrawItem& item : frame.drawItems) {
            if (item.world[3].x == x) {
                return item.decalCount;
            }
        }

        return std::uint32_t{99};
    };
    CHECK(decalsOn(0.0f) == 1);
    CHECK(decalsOn(5.0f) == 0);

    decal.material = {builtin::kDefaultMaterial};
    frame = extractFrame(scene, 1.0f);
    CHECK(frame.decals.empty());
    CHECK(decalsOn(0.0f) == 0);
}

TEST_CASE_FIXTURE(DecalFixture, "Decals: a pooled decal beyond the limit fades the oldest out and removes it")
{
    std::vector<DecalHandle> handles;
    for (int i = 0; i <= kDefaultMaxDecals; ++i) {
        handles.push_back(decals().spawn({dirt}, {0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, Vec3(0.2f), 0.0f));
    }
    // Самая старая гаснет, а не пропадает разом.
    CHECK(decals().alive(handles.front()));
    CHECK(visibilityOf(decals().pooled().front()) == doctest::Approx(1.0f));
    decals().update(kDecalLimitFadeSeconds * 0.5f);
    CHECK(visibilityOf(decals().pooled().front()) == doctest::Approx(0.5f).epsilon(0.01));
    decals().update(kDecalLimitFadeSeconds);
    CHECK_FALSE(decals().alive(handles.front()));
    CHECK(decals().alive(handles[1]));
    CHECK(decals().count() == static_cast<std::size_t>(kDefaultMaxDecals));
}

TEST_CASE_FIXTURE(DecalFixture, "Decals: a pooled decal fades in the last part of its life and goes away")
{
    constexpr float kLife = 4.0f;
    const DecalHandle handle = decals().spawn({dirt}, {0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, Vec3(0.2f), kLife);
    // Гаснет последнюю секунду (четверть жизни - тоже секунда); время идёт
    // разными шагами, как кадры.
    float age = 0.0f;
    for (const float step : {0.7f, 0.9f, 1.1f}) {
        decals().update(step);
        age += step;
        CHECK(visibilityOf(decals().pooled().front()) == doctest::Approx(1.0f));
    }
    decals().update(kLife - kDecalEndFadeSeconds * 0.5f - age);
    CHECK(visibilityOf(decals().pooled().front()) == doctest::Approx(0.5f).epsilon(0.01));
    decals().update(kDecalEndFadeSeconds);
    CHECK_FALSE(decals().alive(handle));
    CHECK(decals().count() == 0);
}

TEST_CASE_FIXTURE(DecalFixture, "Decals: a pooled decal on a moving crate moves with it and goes away with it")
{
    auto& crate = root->addChild<Node3D>("Crate");
    crate.transform().setPosition({2.0f, 0.0f, 0.0f});
    scene->updateTransforms();
    const DecalHandle
        handle = decals().spawn({dirt}, {2.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, Vec3(0.3f), 0.0f, {.attachTo = &crate});
    FrameData frame = extractFrame(*scene, 1.0f);
    REQUIRE(frame.decals.size() == 1);
    CHECK(glm::length(centerOf(frame.decals[0]) - Vec3(2.0f, 0.0f, 0.5f)) < 1e-4f);

    crate.transform().setPosition({2.0f, 1.0f, -3.0f});
    scene->updateTransforms();
    frame = extractFrame(*scene, 1.0f);
    REQUIRE(frame.decals.size() == 1);
    CHECK(glm::length(centerOf(frame.decals[0]) - Vec3(2.0f, 1.0f, -2.5f)) < 1e-4f);

    scene->destroy(crate);
    scene->advance(0.016f);
    CHECK_FALSE(decals().alive(handle));
}

TEST_CASE_FIXTURE(
    DecalFixture,
    "Decals: lists of still meshes under still decals are not rebuilt in frames without changes"
)
{
    auto& far = root->addChild<Node3D>("Far Cube");
    far.transform().setPosition({5.0f, 0.0f, 0.0f});
    far.addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    auto& decal = root->addChild<Node3D>("Decal").addComponent<Decal>();
    decal.material = {dirt};
    scene->updateTransforms();
    const DecalListCache& lists = decals().listCache();

    FrameData frame = extractFrame(*scene, 1.0f);
    const std::uint64_t first = lists.rebuilt();
    CHECK(first == 2);
    for (int i = 0; i < 3; ++i) {
        frame = extractFrame(*scene, 1.0f);
    }
    CHECK(lists.rebuilt() == first);
    // Сдвинулся один куб - пересчитан только он.
    far.transform().setPosition({5.0f, 1.0f, 0.0f});
    scene->updateTransforms();
    frame = extractFrame(*scene, 1.0f);
    CHECK(lists.rebuilt() == first + 1);
    // Выросла декаль - пересчитано всё.
    decal.size = Vec3(2.0f);
    frame = extractFrame(*scene, 1.0f);
    CHECK(lists.rebuilt() == first + 3);
}

TEST_CASE_FIXTURE(DecalFixture, "Decals: fadeOut dims a decal over time and then switches it off")
{
    auto& decal = root->addChild<Node3D>("Decal").addComponent<Decal>();
    decal.material = {dirt};
    constexpr float kFade = 2.0f;
    decal.fadeOut(kFade);
    decals().update(kFade * 0.25f);
    CHECK(decal.fadeFactor() == doctest::Approx(0.75f));
    const FrameData frame = extractFrame(*scene, 1.0f);
    REQUIRE(frame.decals.size() == 1);
    CHECK(frame.decals[0].opacity == doctest::Approx(0.75f));
    decals().update(kFade);
    CHECK_FALSE(decal.enabled());
    CHECK(extractFrame(*scene, 1.0f).decals.empty());
}

TEST_CASE("Decals: Create > Decal puts a visible decal on the wall the scene view looks at, projecting into it")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    editor::EditorSession session{services, serializer, gameModule};
    auto* root = static_cast<Node3D*>(session.editing().createNode(*registry.find("Node3D"), nullptr));
    REQUIRE(root);
    // Стена - куб, лицевая грань на z = -2.5 смотрит к камере.
    auto& wall = root->addChild<Node3D>("Wall");
    wall.transform().setPosition({0.0f, 1.0f, -3.0f});
    wall.addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    session.setViewRay({Vec3(0.0f, 1.0f, 0.0f), math::kWorldForward});

    auto* node = editor::createDecal(session, editor::SnapSettings{});
    REQUIRE(node);
    CHECK(session.selectedNode() == node);
    session.scene().updateTransforms();
    CHECK(glm::length(node->worldPosition() - Vec3(0.0f, 1.0f, -2.5f)) < 1e-3f);
    // Проецирует вдоль своей -Z - в стену.
    CHECK(glm::dot(node->worldForward(), Vec3(0.0f, 0.0f, -1.0f)) == doctest::Approx(1.0f));
    const auto* decal = node->getComponent<Decal>();
    REQUIRE(decal);
    CHECK(decal->material.id == builtin::kDefaultDecalMaterial);

    const NodeId id = node->id();
    REQUIRE(session.undo());
    CHECK(session.scene().find(id) == nullptr);
}

TEST_CASE("Decals: the gizmo of a decal is its box and an arrow along its projection")
{
    const DebugLines box = editor::boxLines(Vec3(1.0f));
    const DebugLines decal = editor::decalLines(Vec3(1.0f));
    CHECK(decal.tested().size() + decal.overlay().size() > box.tested().size() + box.overlay().size());
}
