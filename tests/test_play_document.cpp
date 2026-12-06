#include "TestFiles.hpp"

#include <doctest/doctest.h>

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
#include <yqlora/scene/SceneSerializer.hpp>

#include <filesystem>
#include <fstream>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

struct Fixture {
    Fixture()
    {
        registerEngineTypes(registry);
    }

    TypeRegistry registry;
    SceneSerializer serializer{registry};
    Scene scene{EngineServices::none()};
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "PlayMode: the game runs in a copy that is thrown away on stop")
{
    scene.createRoot<Node3D>("Root");
    PlayMode play{serializer};
    CHECK_FALSE(play.playing());

    REQUIRE(play.start(scene));
    CHECK_FALSE(play.start(scene));
    REQUIRE(play.scene());
    CHECK(play.scene() != &scene);
    CHECK(play.scene()->root()->id() == scene.root()->id());
    // Свой ввод, но те же загруженные ресурсы.
    CHECK(&play.scene()->services().input() != &scene.services().input());
    CHECK(&play.scene()->services().resources() == &scene.services().resources());

    play.scene()->root()->setName("Changed");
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
    PlayMode play{serializer};
    CHECK(play.windowCursor() == CursorMode::Visible);
    REQUIRE(play.start(scene));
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
