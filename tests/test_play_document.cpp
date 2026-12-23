#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/EngineTypes.hpp>
#include <yqlora/editor/PlayMode.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/SceneDocument.hpp>
#include <yqlora/input/Cursor.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <filesystem>
#include <fstream>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

struct Fixture {
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "PlayMode: the game runs in a copy that is thrown away on stop")
{
    scene.createRoot<Node3D>("Root");
    PlayMode play;
    CHECK_FALSE(play.playing());

    REQUIRE(play.start(scene, 0));
    CHECK_FALSE(play.start(scene, 0));
    REQUIRE(play.scene());
    CHECK(play.scene() != &scene);
    // Уровень - ветка под корнем игры, с теми же ID.
    CHECK(play.scene()->root()->name() == kGameRootName);
    Node* level = play.scene()->system<SceneRequests>()->current();
    REQUIRE(level);
    CHECK(level->id() == scene.root()->id());
    // Свой ввод, но те же загруженные ресурсы.
    CHECK(&play.scene()->services().input() != &scene.services().input());
    CHECK(&play.scene()->services().resources() == &scene.services().resources());

    level->setName("Changed");
    CHECK(scene.root()->name() == "Root");

    play.setPaused(true);
    CHECK_FALSE(play.running());
    play.stop();
    CHECK_FALSE(play.playing());
    CHECK_FALSE(play.paused());
    CHECK(play.scene() == nullptr);

    // Без игры пауза не включается.
    play.setPaused(true);
    CHECK_FALSE(play.paused());
}

TEST_CASE_FIXTURE(Fixture, "PlayMode: the game window gives the cursor back on Escape and on losing focus")
{
    // Контекст игрока просит захваченный курсор.
    scene.createRoot<Node3D>("Root").addComponent<InputContext>();
    PlayMode play;
    CHECK(play.windowCursor() == CursorMode::Visible);
    REQUIRE(play.start(scene, 0));
    // У копии свой курсор: стек копии не трогает курсор редактируемой сцены.
    const Cursor& cursor = play.scene()->services().cursor();
    CHECK(&cursor != &scene.services().cursor());
    Input appInput;
    InputFeeder feeder(appInput);
    // Контекст встаёт в стек в первом кадре, курсор - его итог со второго.
    play.update(0.0f, appInput);
    play.update(0.0f, appInput);
    CHECK(cursor.mode() == CursorMode::Locked);
    CHECK(play.windowCursor() == CursorMode::Visible);

    play.setInputFocused(true);
    CHECK(play.windowCursor() == CursorMode::Locked);

    feeder.keyDown(Key::Escape);
    play.update(0.0f, appInput);
    CHECK(play.windowCursor() == CursorMode::Visible);
    // Стек просит то же, редактор просто не отдаёт игре курсор.
    CHECK(cursor.mode() == CursorMode::Locked);
    play.recaptureCursor();
    CHECK(play.windowCursor() == CursorMode::Locked);

    play.setInputFocused(false);
    CHECK(play.windowCursor() == CursorMode::Visible);
    feeder.beginFrame();
    play.update(0.0f, appInput);
    play.setInputFocused(true);
    CHECK(play.windowCursor() == CursorMode::Locked);

    play.stop();
    CHECK(play.windowCursor() == CursorMode::Visible);
}

TEST_CASE_FIXTURE(Fixture, "SceneDocument: a scene that cannot be read leaves the current one")
{
    const auto location = test::freshDirectory("document");
    std::string error;
    Project project = *createProject(location, "Game", serializer, error);

    SceneDocument document{EngineServices::none(), serializer};
    const Scene& documentScene = document.scene();
    const ResourceId startup = project.settings().get<GeneralSettings>().startupScene.id;
    REQUIRE(document.load(project, startup));
    CHECK(document.id() == startup);
    const NodeId root = documentScene.root()->id();

    // Файл, который не читается: сцена и её ID остаются прежними.
    const auto broken = project.directory() / "broken.yscene";
    std::ofstream(broken) << "not json";
    project.resources().scan(project.directory(), Project::reservedNames());
    const ResourceId brokenId = project.resources().id("broken.yscene");
    REQUIRE(brokenId != 0);
    CHECK_FALSE(document.load(project, brokenId));
    CHECK(document.id() == startup);
    CHECK(documentScene.root()->id() == root);

    document.reset(0);
    CHECK(documentScene.empty());
    CHECK(document.path(project).empty());
}
