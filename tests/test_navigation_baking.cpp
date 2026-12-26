#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/NavigationBaking.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/navigation/NavigationMeshData.hpp>
#include <yqlora/navigation/NavigationRegion3D.hpp>
#include <yqlora/navigation/NavigationWorld.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

using namespace yqlora;
using namespace yqlora::editor;

namespace fs = std::filesystem;

namespace {

// Карта пола - доли секунды; дольше - зависло.
constexpr auto kBakeLimit = std::chrono::seconds(60);
constexpr auto kPoll = std::chrono::milliseconds(10);

// Открытый проект: в сцене область навигации с полом 10x10 м.
struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("navigation_baking"), "Game", serializer, error);
        REQUIRE(created);
        directory = created->directory();
        REQUIRE(session.open(*Project::open(directory, registry)));
        REQUIRE_FALSE(session.scenePath().empty());
        region = &session.scene().root()->addChild<NavigationRegion3D>("Region");
        auto& floor = region->addChild<Node3D>("Floor");
        floor.transform().setPosition({0.0f, -0.1f, 0.0f});
        floor.addComponent<BoxCollider>().setSize({10.0f, 0.2f, 10.0f});
    }

    // Запечь и дождаться конца, как кадры редактора.
    void bake()
    {
        NavigationBaking& baking = session.navigationBaking();
        REQUIRE(baking.start(*region));
        CHECK(baking.bakes(*region));
        const auto deadline = std::chrono::steady_clock::now() + kBakeLimit;
        while (baking.running() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(kPoll);
            baking.update();
        }
        REQUIRE_FALSE(baking.running());
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    fs::path directory;
    NavigationRegion3D* region = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "Navigation baking: the editor writes the map next to the scene and sets it, undone in one step"
)
{
    bake();
    const ResourceId baked = region->map.id;
    REQUIRE(baked != 0);
    const auto file = session.project()->resources().path(baked);
    REQUIRE(file);
    CHECK(file->extension() == kNavigationMeshFileExtension);
    CHECK(file->parent_path() == session.scenePath().parent_path());
    CHECK(fs::exists(directory / *file));
    const auto* data = session.resources().find<NavigationMeshData>(baked);
    REQUIRE(data);
    CHECK_FALSE(data->tiles.empty());
    // Редактируемая сцена сразу ищет пути по новой карте.
    CHECK_FALSE(session.scene().system<NavigationWorld>()->findPath({-3.0f, 0.0f, 0.0f}, {3.0f, 0.0f, 0.0f}).empty());

    REQUIRE(session.undo());
    CHECK(region->map.id == 0);
    REQUIRE(session.redo());
    CHECK(region->map.id == baked);

    // Новое запекание пишет в тот же файл.
    bake();
    CHECK(region->map.id == baked);
}

TEST_CASE_FIXTURE(Fixture, "Navigation baking: a cancelled bake writes nothing")
{
    NavigationBaking& baking = session.navigationBaking();
    REQUIRE(baking.start(*region));
    baking.cancel();
    const auto deadline = std::chrono::steady_clock::now() + kBakeLimit;
    while (baking.running() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPoll);
        baking.update();
    }
    CHECK(region->map.id == 0);
}
