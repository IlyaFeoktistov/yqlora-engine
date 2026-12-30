#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineTypes.hpp>
#include <yqlora/editor/ExecutableIcon.hpp>
#include <yqlora/editor/GameBuild.hpp>
#include <yqlora/editor/LogBuffer.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/platform/Process.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/runtime/Player.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

using namespace yqlora;
using namespace yqlora::editor;

namespace fs = std::filesystem;

namespace {

// Сборка модуля игры - настоящий CMake: секунды, на медленной машине дольше.
constexpr auto kBuildTimeout = std::chrono::minutes(5);
constexpr auto kPollInterval = std::chrono::milliseconds(20);
constexpr std::string_view kFrames = "3";

// Проект из шаблона редактора и сборка его игры.
struct GameFixture {
    explicit GameFixture(std::string_view name)
    {
        registerEngineTypes(registry);
        const SceneSerializer serializer(registry);
        std::string error;
        project = createProject(test::freshDirectory(fs::path(name)), "Game", serializer, error);
        REQUIRE(project);
        project->settings().get<GeneralSettings>().gameName = "My Game!";
        setup.engineDirectory = fs::path(YQLORA_PLAYER).parent_path();
        setup.output = gameBuildFolder(*project, currentGamePlatform());
        setup.fileName = gameFileName(*project);
    }

    // Скрипты проекта из шаблона редактора, сборка - набором движка.
    void addScripts()
    {
        ProjectFiles files(*project);
        REQUIRE(files.createScript("scripts", "Spinner", YQLORA_SCRIPT_TEMPLATE_DIR));
        const auto toolchain = loadScriptToolchain(YQLORA_SDK_DIR);
        REQUIRE(toolchain);
        setup.scripts = ScriptBuildSetup{
            .projectDirectory = project->directory(),
            .sdkDirectory = YQLORA_SDK_DIR,
            .toolchain = *toolchain,
            .compiler = project->settings().get<BuildSettings>().compiler,
        };
        setup.compilerDirectory = toolchain->cxxCompiler.parent_path();
    }

    GameBuildResult buildNow()
    {
        REQUIRE(build.start(setup, project->snapshot(registry), registry));
        const auto deadline = std::chrono::steady_clock::now() + kBuildTimeout;
        while (build.building() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(kPollInterval);
        }
        REQUIRE_FALSE(build.building());
        auto result = build.takeResult();
        REQUIRE(result);
        log.collect();

        return *result;
    }

    bool logged(std::string_view text) const
    {
        return std::ranges::any_of(log.entries(), [&](const LogEntry& entry) {
            return entry.message.find(text) != std::string::npos;
        });
    }

    TypeRegistry registry;
    std::optional<Project> project;
    LogBuffer log;
    GameBuild build{log};
    GameBuildSetup setup;
};

} // namespace

TEST_CASE("Game build: names come from the project, the folder from the Build section")
{
    GameFixture fixture("game_build_names");
    CHECK(gameFileName(*fixture.project) == "MyGame");
    fixture.project->settings().get<GeneralSettings>().gameName = "Игра";
    CHECK(gameFileName(*fixture.project) == playerDataName("Game"));

    const fs::path directory = fixture.project->directory();
    CHECK(
        gameBuildFolder(*fixture.project, GamePlatform::Linux)
        == (directory / Project::buildDirectoryName() / kDefaultBuildOutput / "Linux").lexically_normal()
    );
    fixture.project->settings().get<BuildSettings>().output = "../Builds";
    CHECK(
        gameBuildFolder(*fixture.project, GamePlatform::Windows) == (directory / "../Builds/Windows").lexically_normal()
    );
}

TEST_CASE("Game build: the folder holds the player under the game name, the engine, the package and the licenses")
{
    GameFixture fixture("game_build_folder");
    const GameBuildResult result = fixture.buildNow();
    REQUIRE(result.succeeded);
    const fs::path& output = fixture.setup.output;
    CHECK(result.executable == output / ("MyGame" + fs::path(YQLORA_PLAYER).extension().string()));
    CHECK(fs::exists(result.executable));
    CHECK(fs::exists(output / "MyGame.ypak"));
    CHECK(fs::exists(output / YQLORA_ENGINE_LIBRARY_FILE));
    CHECK(fs::exists(output / YQLORA_STEAM_AUDIO_FILE));
    CHECK(fs::exists(output / "assets" / "shaders.ycook"));
    CHECK(fs::exists(output / "assets" / "locales" / "en.json"));
    CHECK(fs::exists(output / "licenses.txt"));
    // Скриптов нет - модуля тоже.
    CHECK_FALSE(fs::exists(output / builtGameModuleFileName()));
    CHECK_FALSE(fs::exists(fs::path(output).concat(".building")));
    CHECK(fixture.logged("The game is built"));

    // Повторная сборка без изменений берёт подготовленное из кэша импорта.
    CHECK(result.cooked > 0);
    const GameBuildResult again = fixture.buildNow();
    REQUIRE(again.succeeded);
    CHECK(again.cooked == 0);
    CHECK(again.cached == result.cooked);

    if (test::hasScreen()) {
        const auto run = platform::runProcess(
            {.program = result.executable,
             .arguments = {"--hidden", "--frames", std::string(kFrames)},
             .workingDirectory = {}},
            [](std::string_view) {
            }
        );
        REQUIRE(run.started);
        CHECK(run.exitCode == 0);
    }
}

TEST_CASE("Game build: a missing resource stops the build and the previous game stays")
{
    GameFixture fixture("game_build_missing");
    REQUIRE(fixture.buildNow().succeeded);
    const fs::path package = fixture.setup.output / "MyGame.ypak";
    const auto built = fs::last_write_time(package);

    fixture.project->settings().get<GeneralSettings>().startupScene = {};
    const GameBuildResult result = fixture.buildNow();
    CHECK_FALSE(result.succeeded);
    CHECK_FALSE(result.stopped);
    CHECK(fixture.logged("no startup scene"));
    CHECK(fixture.logged("resources are not packed"));
    CHECK(fs::last_write_time(package) == built);
    CHECK_FALSE(fs::exists(fs::path(fixture.setup.output).concat(".building")));
}

TEST_CASE("Game build: the module is built with the compiler options of the Build section and goes next to the player")
{
    GameFixture fixture("game_build_scripts");
    fixture.addScripts();
    const GameBuildResult result = fixture.buildNow();
    REQUIRE(result.succeeded);
    CHECK(fs::exists(fixture.setup.output / builtGameModuleFileName()));
    CHECK(fixture.logged("Building scripts (optimized)"));

    if (test::hasScreen()) {
        const auto run = platform::runProcess(
            {.program = result.executable,
             .arguments = {"--hidden", "--frames", std::string(kFrames)},
             .workingDirectory = {}},
            [](std::string_view) {
            }
        );
        REQUIRE(run.started);
        CHECK(run.exitCode == 0);
    }
}

TEST_CASE("Game build: a failed module build stops with the compiler errors in the log")
{
    GameFixture fixture("game_build_broken");
    fixture.addScripts();
    std::ofstream(fixture.project->directory() / "scripts" / "Spinner.cpp", std::ios::app) << "\nthis is not C++\n";
    const GameBuildResult result = fixture.buildNow();
    CHECK_FALSE(result.succeeded);
    CHECK(fixture.log.count(log::Level::Error) > 0);
    CHECK(fixture.logged("its scripts did not build"));
    CHECK_FALSE(fs::exists(fixture.setup.output));
}

TEST_CASE("Game build: a stopped build leaves nothing half written")
{
    GameFixture fixture("game_build_stopped");
    fixture.addScripts();
    REQUIRE(fixture.build.start(fixture.setup, fixture.project->snapshot(fixture.registry), fixture.registry));
    fixture.build.cancel();
    CHECK_FALSE(fixture.build.building());
    const auto result = fixture.build.takeResult();
    REQUIRE(result);
    CHECK(result->stopped);
    CHECK_FALSE(fs::exists(fixture.setup.output));
    CHECK_FALSE(fs::exists(fs::path(fixture.setup.output).concat(".building")));
}

TEST_CASE("Game build: the setup needs this system among the targets and the SDK for scripts")
{
    GameFixture fixture("game_build_setup");
    const fs::path engine = fixture.setup.engineDirectory;
    BuildSettings& build = fixture.project->settings().get<BuildSettings>();
    std::string error;

    build.targets = {currentGamePlatform() == GamePlatform::Linux ? GamePlatform::Windows : GamePlatform::Linux};
    CHECK_FALSE(gameBuildSetup(*fixture.project, std::nullopt, engine, error));
    CHECK(error.find(enumName(currentGamePlatform())) != std::string::npos);

    build.targets = {currentGamePlatform()};
    auto setup = gameBuildSetup(*fixture.project, std::nullopt, engine, error);
    REQUIRE(setup);
    CHECK_FALSE(setup->scripts);
    CHECK(setup->output == gameBuildFolder(*fixture.project, currentGamePlatform()));
    CHECK(setup->fileName == "MyGame");

    ProjectFiles files(*fixture.project);
    REQUIRE(files.createScript("scripts", "Spinner", YQLORA_SCRIPT_TEMPLATE_DIR));
    CHECK_FALSE(gameBuildSetup(*fixture.project, std::nullopt, engine, error));
    CHECK(error.find("SDK") != std::string::npos);
    const auto toolchain = loadScriptToolchain(YQLORA_SDK_DIR);
    REQUIRE(toolchain);
    build.compiler.debugInfo = true;
    setup = gameBuildSetup(*fixture.project, toolchain, engine, error);
    REQUIRE(setup);
    REQUIRE(setup->scripts);
    CHECK(setup->scripts->compiler == ScriptCompileOptions{.optimize = true, .debugInfo = true, .assertions = false});
    CHECK(setup->compilerDirectory == toolchain->cxxCompiler.parent_path());
}

TEST_CASE("Game build: Build and Run starts the built game")
{
    GameFixture fixture("game_build_run");
    fixture.setup.run = true;
    fixture.setup.runArguments = {"--hidden", "--frames", std::string(kFrames)};
    const GameBuildResult result = fixture.buildNow();
    REQUIRE(result.succeeded);
    CHECK(result.launched);
}

TEST_CASE("Executable icon: a picture is scaled by covered pixels, transparent ones do not tint")
{
    // Красные непрозрачные и зелёные прозрачные пиксели через один.
    const IconPicture picture{2, 2, {255, 0, 0, 255, 0, 255, 0, 0, 255, 0, 0, 255, 0, 255, 0, 0}};
    const IconPicture one = scaledIcon(picture, 1);
    CHECK(one.pixels == std::vector<std::uint8_t>{255, 0, 0, 128});
    const IconPicture large = scaledIcon(IconPicture{1, 1, {10, 20, 30, 255}}, 16);
    CHECK(large.pixels.size() == 16 * 16 * 4);
    CHECK(std::ranges::all_of(large.pixels, [&, i = 0](std::uint8_t value) mutable {
        return value == std::array<std::uint8_t, 4>{10, 20, 30, 255}[i++ % 4];
    }));
}

TEST_CASE("Executable icon: an image is BGRA from the bottom row with a mask, the group lists the images")
{
    // Верхняя строка красная, нижняя синяя.
    const IconPicture square{2, 2, {255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255, 0, 0, 255, 255}};
    const std::vector<std::uint8_t> image = iconResource(square);
    constexpr std::size_t kHeader = 40;
    // Маска: строка в 32 бита на каждую из двух строк.
    CHECK(image.size() == kHeader + 2 * 2 * 4 + 2 * 4);
    CHECK(image[8] == 4);
    // Первая строка пикселей - нижняя, синяя: B = 255.
    CHECK(image[kHeader] == 255);
    CHECK(image[kHeader + 2] == 0);

    const std::vector<std::size_t> sizes{100, 50, 30, 10};
    const std::vector<std::uint8_t> group = iconGroupResource(sizes, 1);
    CHECK(group.size() == 6 + 14 * sizes.size());
    CHECK(group[4] == sizes.size());
    // Сторона 256 записывается нулём, 48 - как есть.
    CHECK(group[6] == 0);
    CHECK(group[6 + 14] == 48);
}

TEST_CASE("Game build: the icon of the game goes into the program on Windows")
{
    GameFixture fixture("game_build_icon");
    const std::vector<std::uint8_t> bytes = test::tga(4, 4, std::vector<test::Rgba>(16, test::Rgba{200, 50, 50, 255}));
    test::writeFile(
        fixture.project->directory() / "icon.tga",
        std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
    );
    fixture.project->settings().get<GeneralSettings>().icon = {fixture.project->resources().add("icon.tga")};
    const GameBuildResult result = fixture.buildNow();
    REQUIRE(result.succeeded);
    CHECK_FALSE(fixture.logged("has no icon"));
#if defined(_WIN32)
    HMODULE program = LoadLibraryExW(result.executable.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    REQUIRE(program);
    CHECK(FindResourceA(program, MAKEINTRESOURCEA(1), RT_GROUP_ICON) != nullptr);
    CHECK(FindResourceA(program, MAKEINTRESOURCEA(1), RT_ICON) != nullptr);
    FreeLibrary(program);
#endif
}
