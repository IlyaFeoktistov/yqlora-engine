#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/Display.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputBindings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/GraphicsChoice.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/CheckBox.hpp>
#include <yqlora/ui/Dropdown.hpp>
#include <yqlora/ui/MenuActions.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiScreens.hpp>

#include <filesystem>
#include <optional>
#include <string>

using namespace yqlora;
using namespace yqlora::editor;
namespace fs = std::filesystem;

namespace {

constexpr float kFrame = 0.1f;

// Проект, в котором шаблон создан через "Создать", и игра с его экземпляром.
struct Fixture {
    Fixture()
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        services.setProject(&*project);
        // Окна нет: разрешения экрана задаёт тест.
        services.display().setResolutions({{1280, 720}, {1920, 1080}});
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Level");
    }

    ~Fixture()
    {
        services.setProject(nullptr);
    }

    // Префаб из шаблона kind в проекте и его экземпляр в игре.
    Node& place(UiTemplate kind, std::string_view name)
    {
        ProjectFiles files(*project);
        const auto path = files.createPrefabFromTemplate({}, name, uiTemplateFile(YQLORA_ASSETS_DIR, kind));
        REQUIRE(path);
        Node* instance = scene.instantiate(Ref<Prefab>{project->resources().id(*path)}, *scene.root());
        REQUIRE(instance);
        frame();

        return *instance;
    }

    template <typename Press>
    void frame(Press&& press)
    {
        feeder.beginFrame();
        press();
        services.inputBindings().update(feeder);
        feeder.updateActions(services.inputBindings().actions());
        scene.advance(kFrame);
    }

    void frame()
    {
        frame([] {
        });
    }

    template <typename T = Node>
    T& find(Node& root, std::string_view path)
    {
        auto* node = dynamic_cast<T*>(root.find(path));
        REQUIRE(node);

        return *node;
    }

    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    Scene scene{services};
    fs::path directory = test::freshDirectory("ui_templates");
    std::optional<Project> project;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI templates: the main menu loads its scene, opens the settings and quits")
{
    Node& menu = place(UiTemplate::MainMenu, "Main Menu");
    CHECK(dynamic_cast<UiCanvas*>(&menu));
    auto& play = find<Button>(menu, "Background/Center/Buttons/Play");
    CHECK(play.text() == "menu.play");
    play.getComponent<MenuActions>()->targetScene = {42};
    play.press();
    SceneRequests& requests = *scene.system<SceneRequests>();
    CHECK(requests.pending());

    Node& settings = find(menu, "Settings");
    CHECK_FALSE(settings.active());
    find<Button>(menu, "Background/Center/Buttons/Settings").press();
    CHECK(settings.active());
    find<Button>(settings, "Center/Column/Buttons/Back").press();
    CHECK_FALSE(settings.active());

    find<Button>(menu, "Background/Center/Buttons/Quit").press();
    CHECK(requests.quitRequested());
}

TEST_CASE_FIXTURE(Fixture, "UI templates: the pause menu opens on Pause and pauses the game, Resume closes it")
{
    Node& menu = place(UiTemplate::PauseMenu, "Pause Menu");
    Node& pause = find(menu, "Pause");
    CHECK_FALSE(pause.active());
    frame([&] {
        feeder.keyDown(Key::Escape);
    });
    CHECK(pause.active());
    CHECK(scene.time().scale() == 0.0f);
    frame([&] {
        feeder.keyUp(Key::Escape);
    });
    find<Button>(pause, "Center/Buttons/Resume").press();
    CHECK_FALSE(pause.active());
    CHECK(scene.time().scale() == 1.0f);
}

TEST_CASE_FIXTURE(Fixture, "UI templates: the settings menu changes the resolution and the shadows")
{
    Node& menu = place(UiTemplate::SettingsMenu, "Settings Menu");
    // Шаблон - сам экран: его открывают префабом через MenuActions.
    CHECK(menu.getComponent<UiScreens>() == nullptr);
    auto& resolution = find<Dropdown>(menu, "Center/Column/Resolution/Resolution");
    CHECK(resolution.items() == std::vector<std::string>{"1280 x 720", "1920 x 1080"});
    resolution.onSelected.emit(1);
    CHECK(services.display().chosenResolution() == Resolution{1920, 1080});

    auto& shadows = find<CheckBox>(menu, "Center/Column/Shadows/Shadows");
    CHECK(shadows.toggled());
    shadows.press();
    CHECK(services.graphics().chosenShadows() == false);

    // Строки привязок построены.
    CHECK(find(menu, "Center/Column/Controls/Bindings").children().size() > 5);
}
