#include "yqlora/runtime/Player.hpp"

#include "yqlora/debug/DebugSettings.hpp"
#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/debug/Profiler.hpp"
#include "yqlora/debug/StatsReport.hpp"

#include "yqlora/core/EngineTypes.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/core/LogSettings.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Platform.hpp"
#include "yqlora/platform/SharedLibrary.hpp"
#include "yqlora/project/GeneralSettings.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/FrameExtract.hpp"
#include "yqlora/resource/Package.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/runtime/GameRuntime.hpp"
#include "yqlora/runtime/Splash.hpp"
#include "yqlora/scene/ScenePreload.hpp"
#include "yqlora/scene/SceneRequests.hpp"
#include "yqlora/scripting/GameModule.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/ui/UiDrawList.hpp"

#include <cctype>
#include <charconv>
#include <fstream>
#include <vector>

namespace yqlora {

namespace {

constexpr std::string_view kProjectArgument = "--project";
constexpr std::string_view kPackageArgument = "--package";
constexpr std::string_view kModuleArgument = "--module";
constexpr std::string_view kFramesArgument = "--frames";
constexpr std::string_view kHiddenArgument = "--hidden";
constexpr std::string_view kDebugArgument = "--debug";
constexpr std::string_view kCookedArgument = "--cooked";
constexpr std::string_view kSplashArgument = "--splash";
constexpr std::string_view kStatsArgument = "--stats";
constexpr std::string_view kSceneArgument = "--scene";
// Столько кадров после старта игры - загрузка и сборка шейдеров: в замер не идут.
constexpr int kStatsWarmupFrames = 120;
// Имя модуля игры в папке собранной игры, без расширения системы.
constexpr std::string_view kBuiltGameModuleName = "game";
// Папка данных, если в имени проекта нет латинских букв и цифр.
constexpr std::string_view kDefaultDataName = "YqloraPlayer";

namespace fs = std::filesystem;

std::string dataNameOf(const PlayerOptions& options)
{
    if (!options.package.empty()) {
        std::string error;
        const auto package = Package::open(options.package, error);

        return playerDataName(package ? std::string_view(package->index().projectName) : std::string_view{});
    }
    const auto info = Project::readInfo(options.project);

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
        } else if (argument == kSplashArgument) {
            options.splash = true;
        } else if (
            (argument == kProjectArgument || argument == kPackageArgument || argument == kModuleArgument
             || argument == kFramesArgument || argument == kStatsArgument || argument == kSceneArgument)
            && !hasValue
        ) {
            error = std::string(argument) + " needs a value";

            return std::nullopt;
        } else if (argument == kProjectArgument) {
            options.project = fromUtf8(arguments[++i]);
        } else if (argument == kPackageArgument) {
            options.package = fromUtf8(arguments[++i]);
        } else if (argument == kModuleArgument) {
            options.module = fromUtf8(arguments[++i]);
        } else if (argument == kSceneArgument) {
            options.scene = std::string(arguments[++i]);
        } else if (argument == kStatsArgument) {
            options.statsReport = fromUtf8(arguments[++i]);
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
    if (!options.project.empty() && !options.package.empty()) {
        error = "the player runs either --project <folder> or --package <file>, not both";

        return std::nullopt;
    }

    return options;
}

bool playerShowsSplash(const PlayerOptions& options)
{
    return !options.package.empty() || options.splash;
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

std::string builtGameModuleFileName()
{
    return platform::sharedLibraryFileName(kBuiltGameModuleName);
}

PlayerOptions builtGameOptions(const fs::path& directory, std::string_view name)
{
    PlayerOptions options;
    options.package = directory / fromUtf8(std::string(name) + std::string(kPackageExtension));
    const fs::path module = directory / fromUtf8(builtGameModuleFileName());
    std::error_code ec;
    if (fs::exists(module, ec)) {
        options.module = module;
    }

    return options;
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
    : Application(ApplicationConfig{.name = dataNameOf(options), .hiddenWindow = options.hidden})
    , m_options(std::move(options))
    , m_importer(importer)
    , m_module(registry())
    , m_framesLeft(m_options.frames)
{
}

Player::~Player() = default;

void Player::onStart()
{
    if (!m_options.statsReport.empty()) {
        m_report = std::make_unique<StatsReport>();
        services().stats().setProfiling(true);
        profiler().setEnabled(true);
    }
    const bool packaged = !m_options.package.empty();
    m_project = packaged ? Project::openPackage(m_options.package, registry())
                         : Project::open(m_options.project, registry());
    if (!m_project) {
        log::error(
            "Player: '{}' is not a {} that this engine opens",
            toUtf8(packaged ? m_options.package : m_options.project),
            packaged ? "game package" : "project"
        );
        quit(kPlayerNoProject);

        return;
    }
    // Здесь, а не при загрузке библиотеки: лог к этому времени уже пишется в файл.
    if (m_importer) {
        m_importer(services().resources());
        log::info("Player: the importer is loaded, project sources are cooked when needed");
    } else if (packaged) {
        log::info("Player: resources are read from the game package '{}'", toUtf8(m_options.package));
    } else {
        log::info("Player: no importer ({}), only cooked resources are read", YQLORA_IMPORT_LIBRARY_FILE);
    }
    services().setProject(&*m_project);
    // Статистика по F3 - в игре из папки проекта, а в собранной - если проект разрешил.
    services().stats().setToggleAllowed(!packaged || debugSettingsOf(services()).statisticsInBuiltGame);
    setTitleDetail(m_project->settings().get<GeneralSettings>().gameName);
    // Модуль - до сцены: в ней компоненты его типов. У пакета модуль только
    // указанный: собранной игре его называет builtGameOptions.
    const std::optional<fs::path> module = m_options.module || packaged ? m_options.module
                                                                        : findBuiltGameModule(m_project->directory());
    // Без модуля игра идёт, если скриптов у неё нет; модуль, который не
    // грузится, - сломанная сборка, а не игра без скриптов.
    if (module && !m_module.load(*module)) {
        log::error("Player: the game module '{}' is not loaded", toUtf8(*module));
        quit(kPlayerBadModule);

        return;
    }
    const GeneralSettings& general = m_project->settings().get<GeneralSettings>();
    std::vector<SplashItem> splashes = playerShowsSplash(m_options) ? splashItems(general) : std::vector<SplashItem>{};
    if (splashes.empty()) {
        startGame();

        return;
    }
    // Без стартовой сцены заставку показывать незачем: игра всё равно не начнётся.
    if (!m_project->resources().path(general.startupScene.id)) {
        log::error("Player: project '{}' has no startup scene (General > Startup scene)", m_project->name());
        quit(kPlayerNoStartupScene);

        return;
    }
    m_preload = std::make_unique<ScenePreload>(services());
    m_preload->add(general.startupScene.id);
    for (const Ref<Prefab>& global : general.globalNodes) {
        m_preload->add(global.id);
    }
    for (const SplashItem& splash : splashes) {
        m_preload->add(splash.picture);
    }
    log::info("Player: {} splash screen(s) while the startup scene loads", splashes.size());
    m_splash = std::make_unique<SplashSequence>(std::move(splashes));
}

void Player::startGame()
{
    ResourceId startup = m_project->settings().get<GeneralSettings>().startupScene.id;
    if (!m_options.scene.empty()) {
        const ResourceId chosen = m_project->resources().id(fromUtf8(m_options.scene));
        if (chosen == 0) {
            log::error("Player: there is no scene '{}' in the project", m_options.scene);
            quit(kPlayerNoStartupScene);

            return;
        }
        startup = chosen;
    }
    SceneRequests* scenes = game()->scene().system<SceneRequests>();
    if (!scenes || !scenes->start(Ref<SceneFile>{startup})) {
        log::error("Player: project '{}' has no startup scene that loads (General > Startup scene)", m_project->name());
        quit(kPlayerNoStartupScene);
    }
}

bool Player::splashReady()
{
    const SplashItem* item = m_splash->current();
    if (!item || item->picture == 0 || m_preload->done()) {
        return true;
    }
    const auto path = m_project->resources().path(item->picture);

    return !path || services().resources().isLoaded(*path);
}

void Player::onUpdate(float deltaSeconds)
{
    if (m_splash) {
        const bool loaded = m_preload->step();
        // Картинка, чей файл ещё читается, ждёт его, не тратя своего времени.
        m_splash->advance(splashReady() ? deltaSeconds : 0.0f, input().wasAnythingPressed(), loaded);
        if (m_splash->finished()) {
            m_splash.reset();
            m_preload.reset();
            startGame();
        }
    }
    // Прошлый кадр уже закончен: его статистика и зоны - в замер.
    if (m_report && !m_splash && ++m_framesPlayed > kStatsWarmupFrames && services().stats().size() > 0) {
        m_report->addFrame(services().stats().at(0), profiler().capture(0));
    }
    if (m_options.frames > 0 && --m_framesLeft <= 0) {
        quit(0);
    }
}

void Player::onFrameExtracted(FrameData& frame)
{
    if (!m_splash) {
        return;
    }
    const Vec2 screen = windowPixels();
    UiDrawList list;
    drawSplash(*m_splash, screen, services().fonts(), services().resources(), list);
    // Под заставкой дерева игры ещё нет, и интерфейса в кадре тоже.
    frame.ui.screenSize = screen;
    appendUi(list, services().resources(), frame.ui);
}

void Player::onShutdown()
{
    if (m_report) {
        std::ofstream file(m_options.statsReport);
        file << m_report->text();
        log::info("Player: the stats of {} frames are in '{}'", m_report->frames(), toUtf8(m_options.statsReport));
    }
    services().setProject(nullptr);
}

int runPlayer(int argc, char** argv)
{
    std::vector<std::string_view> arguments(argv + 1, argv + argc);
    std::string error;
    auto options = parsePlayerOptions(arguments, error);
    if (!options) {
        log::error("Player: {}", error);

        return kPlayerBadArguments;
    }
    // Ни проекта, ни пакета - собранная игра: всё лежит рядом с проигрывателем.
    if (options->project.empty() && options->package.empty() && argc > 0) {
        const PlayerOptions built = builtGameOptions(platform::executableDir(), toUtf8(fromUtf8(argv[0]).stem()));
        options->package = built.package;
        options->module = options->module ? options->module : built.module;
    }
    if (options->debug) {
        log::setMinimumLevel(log::Level::Info);
        platform::openConsole();
    }
    // Библиотека импорта живёт дольше проигрывателя: её загрузчики и данные,
    // которые они сделали, уходят вместе с ним.
    std::optional<platform::SharedLibrary> importer;
    ImportEntry entry = nullptr;
    if (!options->cooked && options->package.empty()) {
        importer.emplace(platform::executableDir() / YQLORA_IMPORT_LIBRARY_FILE);
        entry = importer->loaded() ? reinterpret_cast<ImportEntry>(importer->function(kImportEntryName)) : nullptr;
    }
    Player player(*options, entry);

    return player.run();
}

} // namespace yqlora
