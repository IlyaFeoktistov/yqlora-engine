#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/AppPaths.hpp>
#include <yqlora/core/Display.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/PlayerChoices.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/import/PackageBuild.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/platform/Files.hpp>
#include <yqlora/platform/Process.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/runtime/Player.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace yqlora;

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kFrames = "3";
// Строка лога проигрывателя, когда он показывает заставки.
constexpr std::string_view kSplashLine = "splash screen(s) while the startup scene loads";

std::optional<PlayerOptions> parse(std::vector<std::string_view> arguments, std::string& error)
{
    return parsePlayerOptions(arguments, error);
}

int runPlayer(std::vector<std::string> arguments)
{
    const auto result = platform::runProcess(
        {.program = YQLORA_PLAYER, .arguments = std::move(arguments), .workingDirectory = {}},
        [](std::string_view) {
        }
    );
    REQUIRE(result.started);

    return result.exitCode;
}

// Лог последнего запуска проигрывателя с проектом projectName: он пишется в
// папку данных пользователя заново при каждом запуске. Консоль не годится:
// на Windows проигрыватель - оконная программа, его вывод не виден.
std::string playerLog(std::string_view projectName)
{
    return platform::readFile(userDataDirectory(playerDataName(projectName)) / "yqlora.log").value_or("");
}

// Пакет собранной игры из project, как его собирает редактор.
bool buildGamePackage(Project& project, test::EngineRegistry& registry, const fs::path& package)
{
    Input input;
    EngineServices editor(input, registry);
    addImportLoaders(editor.resources());
    editor.setProject(&project);
    std::vector<std::string> errors;
    const bool built = buildPackage(editor.resources(), project, registry, package, errors);
    editor.setProject(nullptr);

    return built;
}

} // namespace

TEST_CASE("Player options: project, module, frames and flags; mistakes are reported")
{
    std::string error;
    const auto options = parse(
        {"--project", "game", "--module", "lib.so", "--frames", "5", "--hidden", "--debug", "--cooked"},
        error
    );
    REQUIRE(options);
    CHECK(options->project == fs::path("game"));
    CHECK(options->module == fs::path("lib.so"));
    CHECK(options->frames == 5);
    CHECK(options->hidden);
    CHECK(options->debug);
    CHECK(options->cooked);
    CHECK_FALSE(parse({"--project", "game"}, error)->cooked);

    const auto packaged = parse({"--package", "game.ypak"}, error);
    REQUIRE(packaged);
    CHECK(packaged->package == fs::path("game.ypak"));
    CHECK(packaged->project.empty());

    // Ни проекта, ни пакета - собранная игра рядом с проигрывателем.
    const auto built = parse({"--hidden"}, error);
    REQUIRE(built);
    CHECK(built->project.empty());
    CHECK(built->package.empty());

    const auto measured = parse({"--project", "game", "--scene", "scenes/Level.yscene", "--stats", "stats.txt"}, error);
    REQUIRE(measured);
    CHECK(measured->scene == "scenes/Level.yscene");
    CHECK(measured->statsReport == fs::path("stats.txt"));
    CHECK_FALSE(parse({"--project", "game", "--stats"}, error));
    CHECK_FALSE(parse({"--project", "game", "--scene"}, error));

    CHECK_FALSE(parse({"--project"}, error));
    CHECK_FALSE(parse({"--package"}, error));
    CHECK_FALSE(parse({"--project", "game", "--package", "game.ypak"}, error));
    CHECK_FALSE(parse({"--project", "game", "--frames", "-1"}, error));
    CHECK_FALSE(parse({"--project", "game", "--frames", "2x"}, error));
    CHECK_FALSE(parse({"--project", "game", "--unknown"}, error));
    CHECK(error.find("--unknown") != std::string::npos);
}

TEST_CASE("Player: a built game is the package and the module next to the player, named after it")
{
    const fs::path folder = test::freshDirectory("player_built");
    PlayerOptions options = builtGameOptions(folder, "MyGame");
    CHECK(options.package == folder / "MyGame.ypak");
    CHECK_FALSE(options.module);

    test::writeFile(folder / builtGameModuleFileName(), "");
    options = builtGameOptions(folder, "MyGame");
    CHECK(options.module == folder / builtGameModuleFileName());
}

TEST_CASE("Player: the newest built game module of the project is found by its records")
{
    const fs::path project = test::freshDirectory("player_module");
    CHECK_FALSE(findBuiltGameModule(project));

    const fs::path older = project / "older.so";
    const fs::path newer = project / "newer.so";
    test::writeFile(older, "");
    test::writeFile(newer, "");
    fs::last_write_time(newer, fs::last_write_time(older) + test::kWriteTimeStep);
    const fs::path builds = project / Project::buildDirectoryName();
    test::writeFile(builds / "debug" / kGameModuleRecordFile, older.string() + "\n");
    test::writeFile(builds / "release" / kGameModuleRecordFile, newer.string() + "\n");
    // Запись о библиотеке, которой уже нет, не берётся.
    test::writeFile(builds / "gone" / kGameModuleRecordFile, (project / "gone.so").string());

    CHECK(findBuiltGameModule(project) == newer);
}

TEST_CASE("Player: the user data folder is named by the latin letters and digits of the project name")
{
    CHECK(playerDataName("My Game 2") == "MyGame2");
    CHECK(playerDataName("Игра") == "YqloraPlayer");
}

TEST_CASE("Display: the choice of the player wins over the project and goes to the file and back")
{
    DisplaySettings project;
    Display display;
    CHECK(display.resolution(project) == kDefaultResolution);
    CHECK(display.windowMode(project) == WindowMode::Windowed);
    CHECK(display.vsync(true));

    const auto revision = display.revision();
    display.setResolution({1920, 1080});
    display.setWindowMode(WindowMode::Borderless);
    display.setVsync(false);
    CHECK(display.revision() > revision);
    CHECK(display.resolution(project) == Resolution{1920, 1080});
    CHECK(display.windowMode(project) == WindowMode::Borderless);
    CHECK_FALSE(display.vsync(true));

    Display back;
    readDisplayChoice(back, displayChoiceToJson(display));
    CHECK(back.chosenResolution() == Resolution{1920, 1080});
    CHECK(back.chosenWindowMode() == WindowMode::Borderless);
    CHECK(back.chosenVsync() == false);

    display.reset();
    CHECK(display.resolution(project) == kDefaultResolution);
    // Неверный файл: ничего не выбрано.
    Display broken;
    readDisplayChoice(broken, nlohmann::json{{"width", "wide"}, {"windowMode", "Sideways"}});
    CHECK_FALSE(broken.chosenResolution());
    CHECK_FALSE(broken.chosenWindowMode());
}

TEST_CASE("Player: runs the startup scene of a project with its game module and exits with a code")
{
    CHECK(runPlayer({"--frames", "x"}) == kPlayerBadArguments);
    // Рядом с проигрывателем нет пакета собранной игры.
    CHECK(runPlayer({"--hidden"}) == kPlayerNoProject);
    const fs::path empty = test::freshDirectory("player_empty");
    CHECK(runPlayer({"--project", empty.string(), "--hidden"}) == kPlayerNoProject);
    if (!test::hasScreen()) {
        MESSAGE("no screen: the player window is not opened");

        return;
    }

    test::EngineRegistry registry;
    const SceneSerializer serializer(registry);
    std::string error;
    auto project = editor::createProject(test::freshDirectory("player_game"), "Game", serializer, error);
    REQUIRE(project);
    const std::string folder = project->directory().string();
    CHECK(runPlayer({"--project", folder, "--hidden", "--frames", std::string(kFrames)}) == 0);
    // Библиотека импорта лежит рядом и подгружается; без неё - только
    // подготовленное, как в собранной игре.
    CHECK(runPlayer({"--project", folder, "--hidden", "--debug", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find("the importer is loaded") != std::string::npos);
    CHECK(runPlayer({"--project", folder, "--hidden", "--debug", "--cooked", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find("only cooked resources") != std::string::npos);
    CHECK(
        runPlayer(
            {"--project", folder, "--module", YQLORA_TEST_GAME_MODULE, "--hidden", "--frames", std::string(kFrames)}
        )
        == 0
    );

    // Сцена вместо стартовой: такой нет - тот же код, что без стартовой.
    CHECK(runPlayer({"--project", folder, "--hidden", "--scene", "scenes/Missing.yscene"}) == kPlayerNoStartupScene);
    // Замер: после кадров загрузки средние идут в файл.
    const fs::path stats = test::freshDirectory("player_stats") / "stats.txt";
    CHECK(runPlayer({"--project", folder, "--hidden", "--frames", "130", "--stats", stats.string()}) == 0);
    const std::string report = platform::readFile(stats).value_or("");
    CHECK(report.starts_with("frames "));
    CHECK_FALSE(report.starts_with("frames 0"));
    CHECK(report.find("CPU stages") != std::string::npos);

    const fs::path broken = test::freshDirectory("player_broken_module") / "broken.so";
    test::writeFile(broken, "not a library");
    CHECK(runPlayer({"--project", folder, "--module", broken.string(), "--hidden"}) == kPlayerBadModule);

    // Собранная игра: всё из пакета, папка проекта не нужна.
    const fs::path package = test::freshDirectory("player_package") / "game.ypak";
    CHECK(buildGamePackage(*project, registry, package));
    CHECK(runPlayer({"--package", package.string(), "--hidden", "--debug", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find("read from the game package") != std::string::npos);
    CHECK(playerLog(project->name()).find(kSplashLine) != std::string::npos);
    CHECK(runPlayer({"--package", (package.parent_path() / "missing.ypak").string(), "--hidden"}) == kPlayerNoProject);

    // Игра из папки проекта начинается сразу со сцены, с --splash - с заставки.
    // Строки лога о заставке пишутся только с --debug.
    CHECK(runPlayer({"--project", folder, "--hidden", "--debug", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find("the importer is loaded") != std::string::npos);
    CHECK(playerLog(project->name()).find(kSplashLine) == std::string::npos);
    CHECK(runPlayer({"--project", folder, "--hidden", "--debug", "--splash", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find(kSplashLine) != std::string::npos);

    // Заставка выключена в General: собранная игра сразу со сцены.
    project->settings().get<GeneralSettings>().engineSplash = false;
    CHECK(buildGamePackage(*project, registry, package));
    CHECK(runPlayer({"--package", package.string(), "--hidden", "--debug", "--frames", std::string(kFrames)}) == 0);
    CHECK(playerLog(project->name()).find("read from the game package") != std::string::npos);
    CHECK(playerLog(project->name()).find(kSplashLine) == std::string::npos);

    const ResourceId startup = project->settings().get<GeneralSettings>().startupScene.id;
    fs::remove(project->directory() / *project->resources().path(startup));
    CHECK(runPlayer({"--project", folder, "--hidden", "--frames", std::string(kFrames)}) == kPlayerNoStartupScene);
}
