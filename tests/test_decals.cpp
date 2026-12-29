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
#include <yqlora/render/DecalGrid.hpp>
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
    "Decals: a decal with a decal material lies in the grid cells its box touches, a surface material is no decal"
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
    const auto decalsOn = [&](float x) {
        return decalsAt(frame.decalGrid, Vec3(x, 0.0f, 0.0f)).size();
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
    // Без замены соседних: все в одной точке.
    for (int i = 0; i <= kDefaultMaxDecals; ++i) {
        handles.push_back(
            decals().spawn({dirt}, {0.0f, 0.0f, 0.5f}, {0.0f, 0.0f, 1.0f}, Vec3(0.2f), 0.0f, {.replaceShare = 0.0f})
        );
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

TEST_CASE_FIXTURE(
    DecalFixture,
    "Decals: a pooled decal replaces those of its material nearer than its share, 0 piles up"
)
{
    const Vec3 normal(0.0f, 0.0f, 1.0f);
    const Vec3 size(0.2f);
    const DecalHandle first = decals().spawn({dirt}, {0.0f, 0.0f, 0.5f}, normal, size, 0.0f);
    // Ближе половины стороны (0.1 м) - вместо прежней.
    const DecalHandle near = decals().spawn({dirt}, {0.05f, 0.0f, 0.5f}, normal, size, 0.0f);
    CHECK_FALSE(decals().alive(first));
    CHECK(decals().alive(near));
    // Дальше - рядом с ней.
    const DecalHandle far = decals().spawn({dirt}, {0.3f, 0.0f, 0.5f}, normal, size, 0.0f);
    CHECK(decals().alive(near));
    CHECK(decals().alive(far));
    // Другой материал в той же точке не заменяет.
    const DecalHandle other = decals().spawn({builtin::kDefaultDecalMaterial}, {0.3f, 0.0f, 0.5f}, normal, size, 0.0f);
    CHECK(decals().alive(far));
    CHECK(decals().alive(other));
    // 0 - копятся.
    const DecalHandle piled = decals().spawn({dirt}, {0.3f, 0.0f, 0.5f}, normal, size, 0.0f, {.replaceShare = 0.0f});
    CHECK(decals().alive(far));
    CHECK(decals().alive(piled));
    CHECK(decals().count() == 4);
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
    "Decals: the grid of still decals is not rebuilt in frames without changes, moving meshes do not rebuild it"
)
{
    auto& far = root->addChild<Node3D>("Far Cube");
    far.transform().setPosition({5.0f, 0.0f, 0.0f});
    far.addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
    auto& decal = root->addChild<Node3D>("Decal").addComponent<Decal>();
    decal.material = {dirt};
    scene->updateTransforms();
    const DecalGridCache& grid = decals().gridCache();

    FrameData frame = extractFrame(*scene, 1.0f);
    const std::uint64_t first = grid.rebuilt();
    CHECK(first == 1);
    for (int i = 0; i < 3; ++i) {
        frame = extractFrame(*scene, 1.0f);
    }
    CHECK(grid.rebuilt() == first);
    // Сдвинулся куб - сетка декалей та же.
    far.transform().setPosition({5.0f, 1.0f, 0.0f});
    scene->updateTransforms();
    frame = extractFrame(*scene, 1.0f);
    CHECK(grid.rebuilt() == first);
    // Выросла декаль - сетка строится заново.
    decal.size = Vec3(2.0f);
    frame = extractFrame(*scene, 1.0f);
    CHECK(grid.rebuilt() == first + 1);
}

TEST_CASE("Decals: the grid keeps every decal of a crowded floor, in blend order, and a huge one in the shared bucket")
{
    // 300 следов на полу 4 x 4 м (прежде на один меш ложилось не больше 16),
    // под ними лужа 20 x 20 м с приоритетом ниже и пятно 400 м - шире
    // предела кубов.
    FrameData frame;
    const auto add = [&](const Vec3& center, const Vec3& size, int priority) {
        const Mat4 box = glm::scale(glm::translate(Mat4(1.0f), center), size);
        frame.decals.push_back({
            .worldToDecal = glm::inverse(box),
            .bounds = {.min = center - size * 0.5f, .max = center + size * 0.5f},
            .priority = priority,
        });
    };
    constexpr int kHoles = 300;
    for (int i = 0; i < kHoles; ++i) {
        const float x = static_cast<float>(i % 20) * 0.2f;
        const float z = static_cast<float>(i / 20) * 0.2f;
        add(Vec3(x, 0.0f, z), Vec3(0.1f), 1);
    }
    add(Vec3(0.0f), Vec3(20.0f, 0.4f, 20.0f), 0);
    add(Vec3(0.0f), Vec3(400.0f, 0.4f, 400.0f), 0);
    buildDecalGrid(frame);

    // Порядок наложения: сначала приоритет 0 (большая коробка раньше),
    // потом следы.
    CHECK(frame.decals[0].bounds.max.x == doctest::Approx(200.0f));
    CHECK(frame.decals[1].bounds.max.x == doctest::Approx(10.0f));
    std::size_t total = 0;
    for (int i = 0; i < kHoles; ++i) {
        const Vec3 at(static_cast<float>(i % 20) * 0.2f, 0.0f, static_cast<float>(i / 20) * 0.2f);
        const std::vector<std::uint32_t> here = decalsAt(frame.decalGrid, at);
        CAPTURE(i);
        REQUIRE(here.size() >= 3);
        CHECK(std::ranges::is_sorted(here));
        CHECK(here[0] == 0);
        CHECK(here[1] == 1);
        // След в этой точке - среди номеров её ячейки.
        const auto hole = std::ranges::find_if(here, [&](std::uint32_t index) {
            const Vec3 local = Vec3(frame.decals[index].worldToDecal * Vec4(at, 1.0f));
            return index > 1 && glm::all(glm::lessThanEqual(glm::abs(local), Vec3(0.5f)));
        });
        CHECK(hole != here.end());
        total = std::max(total, here.size());
    }
    // Ячейка 2 x 2 м держит только свои следы, а не все 300.
    CHECK(total < kHoles / 2);
    // Далеко от следов - только лужа и пятно, за лужей - только пятно.
    CHECK(decalsAt(frame.decalGrid, Vec3(8.0f, 0.0f, -8.0f)) == std::vector<std::uint32_t>{0, 1});
    CHECK(decalsAt(frame.decalGrid, Vec3(50.0f, 0.0f, 0.0f)) == std::vector<std::uint32_t>{0});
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
