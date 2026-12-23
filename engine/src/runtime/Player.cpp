#include "yqlora/runtime/Player.hpp"

#include "yqlora/core/EngineTypes.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/LogSettings.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Platform.hpp"
#include "yqlora/platform/SharedLibrary.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/runtime/GameRuntime.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/scripting/GameModule.hpp"

#include <cctype>
#include <charconv>
#include <vector>

namespace yqlora {

namespace {

constexpr std::string_view kProjectArgument = "--project";
constexpr std::string_view kModuleArgument = "--module";
constexpr std::string_view kFramesArgument = "--frames";
constexpr std::string_view kHiddenArgument = "--hidden";
constexpr std::string_view kDebugArgument = "--debug";
constexpr std::string_view kCookedArgument = "--cooked";
// Папка данных, если в имени проекта нет латинских букв и цифр.
constexpr std::string_view kDefaultDataName = "YqloraPlayer";

namespace fs = std::filesystem;

std::string dataNameOf(const fs::path& projectDirectory)
{
    const auto info = Project::readInfo(projectDirectory);

    return playerDataName(info ? info->name : std::string_view{});
}

} // namespace

std::optional<PlayerOptions> parsePlayerOptions(std::span<const std::string_view> arguments, std::string& error)
{
    PlayerOptions options;
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];
        const bool hasValue = i + 1 < arguments.size();
        if (argument == kHiddenArgument) {
            options.hidden = true;
        } else if (argument == kDebugArgument) {
            options.debug = true;
        } else if (argument == kCookedArgument) {
            options.cooked = true;
        } else if (
            (argument == kProjectArgument || argument == kModuleArgument || argument == kFramesArgument) && !hasValue
        ) {
            error = std::string(argument) + " needs a value";

            return std::nullopt;
        } else if (argument == kProjectArgument) {
            options.project = fromUtf8(arguments[++i]);
        } else if (argument == kModuleArgument) {
            options.module = fromUtf8(arguments[++i]);
        } else if (argument == kFramesArgument) {
            const std::string_view value = arguments[++i];
            const auto [end, failure] = std::from_chars(value.data(), value.data() + value.size(), options.frames);
            if (failure != std::errc{} || end != value.data() + value.size() || options.frames < 0) {
                error = "--frames needs a whole number from 0";

                return std::nullopt;
            }
        } else {
            error = "unknown argument " + std::string(argument);

            return std::nullopt;
        }
    }
    if (options.project.empty()) {
        error = "the player needs --project <folder>";

        return std::nullopt;
    }

    return options;
}

std::optional<fs::path> findBuiltGameModule(const fs::path& projectDirectory)
{
    std::optional<fs::path> newest;
    fs::file_time_type newestTime{};
    std::error_code ec;
    for (const fs::directory_entry& build :
         fs::directory_iterator(projectDirectory / Project::buildDirectoryName(), ec)) {
        const auto library = readGameModuleRecord(build.path());
        if (!library) {
            continue;
        }
        const auto time = fs::last_write_time(*library, ec);
        if (!ec && (!newest || time > newestTime)) {
            newest = *library;
            newestTime = time;
        }
    }

    return newest;
}

std::string playerDataName(std::string_view projectName)
{
    std::string name;
    for (const char letter : projectName) {
        if (std::isalnum(static_cast<unsigned char>(letter)) != 0 && static_cast<unsigned char>(letter) < 0x80) {
            name.push_back(letter);
        }
    }

    return name.empty() ? std::string(kDefaultDataName) : name;
}

Player::Player(PlayerOptions options, ImportEntry importer)
    : Application(ApplicationConfig{.name = dataNameOf(options.project), .hiddenWindow = options.hidden})
    , m_options(std::move(options))
    , m_importer(importer)
    , m_module(registry())
    , m_framesLeft(m_options.frames)
{
}

Player::~Player() = default;

void Player::onStart()
{
    m_project = Project::open(m_options.project, registry());
    if (!m_project) {
        log::error("Player: '{}' is not a project that this engine opens", toUtf8(m_options.project));
        quit(kPlayerNoProject);

        return;
    }
    // Здесь, а не при загрузке библиотеки: лог к этому времени уже пишется в файл.
    if (m_importer) {
        m_importer(services().resources());
        log::info("Player: the importer is loaded, project sources are cooked when needed");
    } else {
        log::info("Player: no importer ({}), only cooked resources are read", YQLORA_IMPORT_LIBRARY_FILE);
    }
    services().setProject(&*m_project);
    setTitleDetail(m_project->settings().get<GeneralSettings>().gameName);
    // Модуль - до сцены: в ней компоненты его типов.
    const std::optional<fs::path> module = m_options.module ? m_options.module
                                                            : findBuiltGameModule(m_project->directory());
    // Без модуля игра идёт, если скриптов у неё нет; модуль, который не
    // грузится, - сломанная сборка, а не игра без скриптов.
    if (module && !m_module.load(*module)) {
        log::error("Player: the game module '{}' is not loaded", toUtf8(*module));
        quit(kPlayerBadModule);

        return;
    }
    const ResourceId startup = m_project->settings().get<GeneralSettings>().startupScene.id;
    SceneRequests* scenes = game()->scene().system<SceneRequests>();
    if (!scenes || !scenes->start(Ref<SceneFile>{startup})) {
        log::error("Player: project '{}' has no startup scene that loads (General > Startup scene)", m_project->name());
        quit(kPlayerNoStartupScene);
    }
}

void Player::onUpdate(float /*deltaSeconds*/)
{
    if (m_options.frames > 0 && --m_framesLeft <= 0) {
        quit(0);
    }
}

void Player::onShutdown()
{
    services().setProject(nullptr);
}

int runPlayer(int argc, char** argv)
{
    std::vector<std::string_view> arguments(argv + 1, argv + argc);
    std::string error;
    const auto options = parsePlayerOptions(arguments, error);
    if (!options) {
        log::error("Player: {}", error);

        return kPlayerBadArguments;
    }
    if (options->debug) {
        log::setMinimumLevel(log::Level::Info);
        platform::openConsole();
    }
    // Библиотека импорта живёт дольше проигрывателя: её загрузчики и данные,
    // которые они сделали, уходят вместе с ним.
    std::optional<platform::SharedLibrary> importer;
    ImportEntry entry = nullptr;
    if (!options->cooked) {
        importer.emplace(platform::executableDir() / YQLORA_IMPORT_LIBRARY_FILE);
        entry = importer->loaded() ? reinterpret_cast<ImportEntry>(importer->function(kImportEntryName)) : nullptr;
    }
    Player player(*options, entry);

    return player.run();
}

} // namespace yqlora
