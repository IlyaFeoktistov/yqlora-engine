#include "yqlora/editor/GameBuild.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/editor/ExecutableIcon.hpp"
#include "yqlora/editor/LogBuffer.hpp"
#include "yqlora/import/ImportLoaders.hpp"
#include "yqlora/import/PackageBuild.hpp"
#include "yqlora/platform/Process.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/EngineLoaders.hpp"
#include "yqlora/resource/ImportCache.hpp"
#include "yqlora/resource/Package.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/runtime/Player.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <format>
#include <utility>
#include <vector>

namespace yqlora::editor {

namespace {

namespace fs = std::filesystem;

// Ресурсы движка, которые нужны игре: набор шейдеров и переводы движка.
// Шрифты, темы и шаблоны в assets - только редактору.
constexpr std::string_view kAssetsFolder = "assets";
constexpr std::string_view kShaderPackFile = "shaders.ycook";
constexpr std::string_view kLocalesFolder = "locales";
constexpr std::string_view kLicensesFile = "licenses.txt";
// Собранная игра пишется рядом и встаёт на место прежней, когда готова.
constexpr std::string_view kStagingSuffix = ".building";
#if defined(_WIN32)
// Библиотеки времени выполнения MinGW, от которых зависят библиотека
// движка и модуль игры: на машине игрока их нет. Берутся из папки компилятора.
constexpr std::array<std::string_view, 3> kMinGwRuntime{
    "libgcc_s_seh-1.dll",
    "libstdc++-6.dll",
    "libwinpthread-1.dll",
};
#endif

// Строка сборки игры в лог.
void note(LogBuffer& log, log::Level level, std::string message)
{
    log.add({.level = level, .source = LogSource::Build, .message = std::move(message), .directory = {}});
}

// Копирует файл; false с причиной в лог.
bool copyFile(LogBuffer& log, const fs::path& from, const fs::path& to)
{
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    if (ec) {
        note(log, log::Level::Error, std::format("Cannot copy '{}': {}", toUtf8(from), ec.message()));

        return false;
    }

    return true;
}

} // namespace

fs::path gameBuildFolder(const Project& project, GamePlatform platform)
{
    const std::string& output = project.settings().get<BuildSettings>().output;
    fs::path folder = output.empty() ? project.directory() / Project::buildDirectoryName() / kDefaultBuildOutput
                                     : fromUtf8(output);
    if (folder.is_relative()) {
        folder = project.directory() / folder;
    }

    return (folder / std::string(enumName(platform))).lexically_normal();
}

std::optional<GameBuildSetup> gameBuildSetup(
    const Project& project,
    const std::optional<ScriptToolchain>& toolchain,
    const fs::path& engineDirectory,
    std::string& error
)
{
    const BuildSettings& build = project.settings().get<BuildSettings>();
    const GamePlatform platform = currentGamePlatform();
    if (std::ranges::find(build.targets, platform) == build.targets.end()) {
        error = std::format("{} is not among the target systems of the Build section", enumName(platform));

        return std::nullopt;
    }
    GameBuildSetup setup;
    setup.engineDirectory = engineDirectory;
    setup.output = gameBuildFolder(project, platform);
    setup.fileName = gameFileName(project);
    if (toolchain) {
        setup.compilerDirectory = toolchain->cxxCompiler.parent_path();
    }
    if (hasGameSources(project.directory())) {
        if (!toolchain) {
            error = "The engine SDK is missing: the scripts of the game cannot be built";

            return std::nullopt;
        }
        setup.scripts = ScriptBuildSetup{
            .projectDirectory = project.directory(),
            .sdkDirectory = sdkDirectory(),
            .toolchain = *toolchain,
            .configuration = std::string(enumName(build.configuration)),
        };
    }

    return setup;
}

std::string gameFileName(const Project& project)
{
    std::string name;
    for (const char letter : project.settings().get<GeneralSettings>().gameName) {
        const auto byte = static_cast<unsigned char>(letter);
        if (byte < 0x80 && (std::isalnum(byte) != 0 || letter == '-' || letter == '_')) {
            name.push_back(letter);
        }
    }

    return name.empty() ? playerDataName(project.name()) : name;
}

GameBuild::GameBuild(LogBuffer& log)
    : m_log(log)
{
}

GameBuild::~GameBuild()
{
    cancel();
}

bool GameBuild::start(GameBuildSetup setup, Project project, const TypeRegistry& registry)
{
    const std::scoped_lock lock(m_mutex);
    if (m_running) {
        return false;
    }
    // Прошлый поток уже закончил (m_running сброшен), join не ждёт.
    if (m_worker.joinable()) {
        m_worker.join();
    }
    m_running = true;
    m_result.reset();
    m_progress = {};
    m_project = std::move(project);
    m_worker = std::jthread([this, setup = std::move(setup), &registry](std::stop_token stop) {
        run(setup, *m_project, registry, stop);
    });

    return true;
}

bool GameBuild::building() const
{
    const std::scoped_lock lock(m_mutex);

    return m_running;
}

GameBuildProgress GameBuild::progress() const
{
    const std::scoped_lock lock(m_mutex);

    return m_progress;
}

std::optional<GameBuildResult> GameBuild::takeResult()
{
    const std::scoped_lock lock(m_mutex);

    return std::exchange(m_result, std::nullopt);
}

void GameBuild::requestStop()
{
    m_worker.request_stop();
}

void GameBuild::cancel()
{
    if (m_worker.joinable()) {
        m_worker.request_stop();
        m_worker.join();
    }
}

void GameBuild::setProgress(GameBuildStep step, float fraction)
{
    const std::scoped_lock lock(m_mutex);
    m_progress = {step, fraction};
}

void GameBuild::run(const GameBuildSetup& setup, Project& project, const TypeRegistry& registry, std::stop_token stop)
{
    const auto started = std::chrono::steady_clock::now();
    GameBuildResult result;
    const auto finish = [&] {
        result.stopped = stop.stop_requested() && !result.succeeded;
        if (result.stopped) {
            note(m_log, log::Level::Warning, "The game build is stopped");
        }
        const std::scoped_lock lock(m_mutex);
        m_result = result;
        m_running = false;
    };
    note(m_log, log::Level::Info, std::format("Building the game into '{}'", toUtf8(setup.output)));

    std::optional<fs::path> module;
    if (setup.scripts) {
        setProgress(GameBuildStep::Scripts, 0.0f);
        const ScriptBuildResult scripts = buildGameModule(*setup.scripts, m_log, stop);
        if (!scripts.succeeded) {
            if (!stop.stop_requested()) {
                note(m_log, log::Level::Error, "The game is not built: its scripts did not build");
            }
            finish();

            return;
        }
        module = scripts.library;
    }

    const fs::path staging = fs::path(setup.output).concat(kStagingSuffix);
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);

    setProgress(GameBuildStep::Resources, 0.0f);
    std::optional<IconPicture> icon;
    {
        // Свой кэш: правки в редакторе сборке не мешают, .meta не пишутся.
        ResourceCache cache;
        addEngineLoaders(cache);
        addImportLoaders(cache);
        cache.setProject(&project);
        std::vector<std::string> errors;
        const PackageBuildControl control{
            .stop = stop,
            .progress = [this](std::size_t written, std::size_t total) {
                setProgress(GameBuildStep::Resources, static_cast<float>(written) / static_cast<float>(total));
            },
        };
        const fs::path package = staging / fromUtf8(setup.fileName + std::string(kPackageExtension));
        const bool packed = buildPackage(cache, project, registry, package, errors, control);
        // Значок программы - из иконки окна (General), пока кэш с ней жив.
        const ResourceId iconId = project.settings().get<GeneralSettings>().icon.id;
        if (const TextureData* texture = packed && iconId != 0 ? cache.find<TextureData>(iconId) : nullptr) {
            icon = IconPicture{texture->width, texture->height, displayPixels(*texture)};
        }
        result.cooked = cache.importCache().cooked();
        result.cached = cache.importCache().hits();
        cache.setProject(nullptr);
        if (!packed) {
            if (!stop.stop_requested()) {
                for (std::string& error : errors) {
                    note(m_log, log::Level::Error, std::move(error));
                }
                note(m_log, log::Level::Error, "The game is not built: its resources are not packed");
            }
            fs::remove_all(staging, ec);
            finish();

            return;
        }
    }

    setProgress(GameBuildStep::Folder, 0.0f);
    const fs::path player = setup.engineDirectory / YQLORA_PLAYER_FILE;
    const fs::path executable = fromUtf8(setup.fileName + toUtf8(player.extension()));
    const fs::path assets = setup.engineDirectory / kAssetsFolder;
    bool copied = copyFile(m_log, player, staging / executable)
                  && copyFile(
                      m_log,
                      setup.engineDirectory / YQLORA_ENGINE_LIBRARY_FILE,
                      staging / YQLORA_ENGINE_LIBRARY_FILE
                  )
                  && copyFile(m_log, setup.engineDirectory / YQLORA_STEAM_AUDIO_FILE, staging / YQLORA_STEAM_AUDIO_FILE)
                  && copyFile(m_log, assets / kShaderPackFile, staging / kAssetsFolder / kShaderPackFile)
                  && copyFile(m_log, setup.engineDirectory / kLicensesFile, staging / kLicensesFile);
    if (copied && icon) {
        std::string error;
        if (!setExecutableIcon(staging / executable, *icon, error)) {
            note(m_log, log::Level::Warning, "The game has no icon: " + error);
        }
    }
    if (copied && module) {
        copied = copyFile(m_log, *module, staging / fromUtf8(builtGameModuleFileName()));
    }
    if (copied) {
        fs::copy(assets / kLocalesFolder, staging / kAssetsFolder / kLocalesFolder, fs::copy_options::recursive, ec);
        copied = !ec;
        if (ec) {
            note(m_log, log::Level::Error, std::format("Cannot copy the engine translations: {}", ec.message()));
        }
    }
#if defined(_WIN32)
    for (const std::string_view runtime : kMinGwRuntime) {
        const fs::path library = setup.compilerDirectory / runtime;
        if (copied && fs::exists(library, ec)) {
            copied = copyFile(m_log, library, staging / runtime);
        }
    }
#endif
    if (copied && !stop.stop_requested()) {
        fs::remove_all(setup.output, ec);
        if (!ec) {
            fs::rename(staging, setup.output, ec);
        }
        if (ec) {
            note(
                m_log,
                log::Level::Error,
                std::format("Cannot replace '{}' (is the game still running?): {}", toUtf8(setup.output), ec.message())
            );
            copied = false;
        }
    }
    if (!copied || stop.stop_requested()) {
        fs::remove_all(staging, ec);
        finish();

        return;
    }

    result.succeeded = true;
    result.executable = setup.output / executable;
    const std::chrono::duration<float> elapsed = std::chrono::steady_clock::now() - started;
    note(
        m_log,
        log::Level::Info,
        std::format(
            "The game is built in {:.1f} s ({} files cooked, {} from the import cache): '{}'",
            elapsed.count(),
            result.cooked,
            result.cached,
            toUtf8(result.executable)
        )
    );
    if (setup.run) {
        const platform::LaunchResult launch = platform::launchDetached(
            {.program = result.executable, .arguments = setup.runArguments, .workingDirectory = setup.output}
        );
        result.launched = launch.started;
        if (!launch.started) {
            note(m_log, log::Level::Error, std::format("Cannot start the built game: {}", launch.error));
        }
    }
    setProgress(GameBuildStep::Folder, 1.0f);
    finish();
}

} // namespace yqlora::editor
