#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineTypes.hpp>
#include <yqlora/editor/GameBuild.hpp>
#include <yqlora/editor/LogBuffer.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/platform/Process.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/resource/ImportCache.hpp>
#include <yqlora/runtime/Player.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <thread>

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
            .configuration = std::string(enumName(project->settings().get<BuildSettings>().configuration)),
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

    // Файлы кэша импорта и время их записи.
    std::map<fs::path, fs::file_time_type> cookedFiles() const
    {
        std::map<fs::path, fs::file_time_type> files;
        std::error_code ec;
        const fs::path cache = project->directory() / Project::buildDirectoryName() / kImportCacheFolder;
        for (const auto& entry : fs::recursive_directory_iterator(cache, ec)) {
            if (entry.path().extension() == kCookedFileExtension) {
                files[entry.path()] = entry.last_write_time();
            }
        }

        return files;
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
    CHECK(fs::exists(output / "assets" / "shaders.ycook"));
    CHECK(fs::exists(output / "assets" / "locales" / "en.json"));
    CHECK(fs::exists(output / "licenses.txt"));
    // Скриптов нет - модуля тоже.
    CHECK_FALSE(fs::exists(output / builtGameModuleFileName()));
    CHECK_FALSE(fs::exists(fs::path(output).concat(".building")));
    CHECK(fixture.logged("The game is built"));

    // Повторная сборка без изменений берёт подготовленное из кэша импорта.
    const auto cooked = fixture.cookedFiles();
    REQUIRE_FALSE(cooked.empty());
    REQUIRE(fixture.buildNow().succeeded);
    CHECK(fixture.cookedFiles() == cooked);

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

TEST_CASE("Game build: the module is built in the configuration of the Build section and goes next to the player")
{
    GameFixture fixture("game_build_scripts");
    fixture.addScripts();
    const GameBuildResult result = fixture.buildNow();
    REQUIRE(result.succeeded);
    CHECK(fs::exists(fixture.setup.output / builtGameModuleFileName()));
    CHECK(fixture.logged("Building scripts (Release)"));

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
