#include "EngineRegistry.hpp"
#include "GltfBuilder.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/SaveData.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/Record.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneBranches.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/ui/UiStyle.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// События жизненного цикла всех Probe по порядку: "start A", "stop Child".
std::vector<std::string> g_events;

struct Probe final : Component {
    YQLORA_TYPE(Probe, Component)

    void onStart() override
    {
        g_events.push_back("start " + owner()->name());
    }

    void onStop() override
    {
        g_events.push_back("stop " + owner()->name());
    }
};

// Что видел Switcher сразу после просьбы; живёт дольше уровня, который
// уничтожается вместе с ним.
struct SwitchSeen {
    std::string level;
    bool pending = false;
};

SwitchSeen g_seen;

// В первом onUpdate просит сменить уровень на target.
struct Switcher final : Component {
    YQLORA_TYPE(Switcher, Component)

    void onUpdate(float /*deltaSeconds*/) override
    {
        if (requested) {
            return;
        }
        requested = true;
        SceneRequests& scenes = *owner()->scene()->system<SceneRequests>();
        scenes.load(Ref<SceneFile>{target});
        g_seen = {scenes.current()->name(), scenes.pending()};
    }

    ResourceId target = 0;
    bool requested = false;
};

// Галерея картинок: уровень, которому нужно много текстур.
struct Gallery final : Component {
    YQLORA_TYPE(Gallery, Component)

    std::vector<Ref<TextureAsset>> pictures;
};

// Сколько текстур у большого уровня: их чтение занимает не один кадр.
constexpr int kPictures = 50;
// Предел ожидания загрузки в фоне по часам, а не по кадрам: пустой кадр
// длится микросекунды, и на занятой машине (сборка рядом) рабочий поток
// не успевал за 10000 кадров.
constexpr auto kLoadTimeout = std::chrono::seconds(30);

bool beforeTimeout(std::chrono::steady_clock::time_point deadline)
{
    std::this_thread::yield();

    return std::chrono::steady_clock::now() < deadline;
}

struct Fixture {
    Fixture()
    {
        g_events.clear();
        g_seen = {};
        registry.registerComponent<Probe>();
        registry.registerComponent<Switcher>();
        registry.registerComponent<Gallery>().property("pictures", &Gallery::pictures);
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        services.setProject(&*project);
        game.setPlaying(true);
    }

    // Сцена или префаб из корня name с ребёнком Child; у обоих Probe.
    ResourceId writeTree(const std::string& file, const std::string& name)
    {
        Scene scene{services};
        auto& root = scene.createRoot<Node3D>(name);
        root.addComponent<Probe>();
        root.addChild<Node3D>("Child").addComponent<Probe>();
        REQUIRE(serializer.save(scene, directory / file));

        return project->resources().add(file);
    }

    // Уровень Big с галереей из kPictures текстур; ID текстур - в pictures.
    ResourceId writeGallery(std::vector<ResourceId>& pictures)
    {
        addImportLoaders(services.resources());
        for (int i = 0; i < kPictures; ++i) {
            const std::vector<std::uint8_t> bytes = test::tga(
                4,
                4,
                std::vector<test::Rgba>(16, test::Rgba{static_cast<std::uint8_t>(i), 0, 0, 255})
            );
            const std::string file = "pictures/" + std::to_string(i) + ".tga";
            test::writeFile(
                directory / file,
                std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size())
            );
            pictures.push_back(project->resources().add(file));
        }
        Scene scene{services};
        auto& gallery = scene.createRoot<Node3D>("Big").addComponent<Gallery>();
        for (const ResourceId id : pictures) {
            gallery.pictures.push_back({id});
        }
        REQUIRE(serializer.save(scene, directory / "Big.yscene"));

        return project->resources().add("Big.yscene");
    }

    SceneRequests& scenes()
    {
        return *game.system<SceneRequests>();
    }

    fs::path directory = test::freshDirectory("scene_requests");
    test::EngineRegistry registry;
    std::optional<Project> project;
    Input input;
    EngineServices services{input, registry};
    SceneSerializer serializer{registry};
    Scene game{services};
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Scenes: a switch requested in onUpdate happens after the frame, the old level stops")
{
    const ResourceId first = writeTree("First.yscene", "First");
    const ResourceId second = writeTree("Second.yscene", "Second");
    REQUIRE(scenes().start(Ref<SceneFile>{first}));
    CHECK(game.root()->name() == kGameRootName);
    REQUIRE(scenes().current());
    CHECK(scenes().current()->name() == "First");
    CHECK(scenes().currentScene().id == first);
    scenes().current()->addComponent<Switcher>().target = second;

    game.advance(kFrame);
    // Весь кадр шёл со старым уровнем.
    CHECK(g_seen.level == "First");
    CHECK(g_seen.pending);
    CHECK_FALSE(scenes().pending());
    REQUIRE(scenes().current());
    CHECK(scenes().current()->name() == "Second");
    CHECK(scenes().currentScene().id == second);
    CHECK(game.root()->children().size() == 1);
    CHECK(g_events == std::vector<std::string>{"start First", "start Child", "stop Child", "stop First"});

    // Новый уровень начинает со следующего кадра.
    g_events.clear();
    game.advance(kFrame);
    CHECK(g_events == std::vector<std::string>{"start Second", "start Child"});
}

TEST_CASE_FIXTURE(Fixture, "Scenes: a global node survives two switches")
{
    const ResourceId first = writeTree("First.yscene", "First");
    const ResourceId second = writeTree("Second.yscene", "Second");
    const ResourceId manager = writeTree("Manager.yprefab", "Manager");
    project->settings().get<GeneralSettings>().globalNodes = {Ref<Prefab>{manager}};

    REQUIRE(scenes().start(Ref<SceneFile>{first}));
    REQUIRE(game.root()->children().size() == 2);
    Node* global = game.root()->children().front().get();
    CHECK(global->name() == "Manager");
    const NodeId globalId = global->id();
    game.advance(kFrame);

    scenes().load(Ref<SceneFile>{second});
    game.advance(kFrame);
    scenes().load(Ref<SceneFile>{first});
    game.advance(kFrame);

    CHECK(game.find(globalId) == global);
    CHECK(scenes().current()->name() == "First");
    // Глобальный впереди, уровень - последним ребёнком корня.
    CHECK(game.root()->children().front().get() == global);
    CHECK(game.root()->children().back().get() == scenes().current());
    CHECK(std::ranges::count(g_events, std::string("start Manager")) == 1);
    CHECK(std::ranges::count(g_events, std::string("stop Manager")) == 0);
}

TEST_CASE_FIXTURE(Fixture, "Scenes: reload starts the level again, a scene that does not load keeps the level")
{
    const ResourceId first = writeTree("First.yscene", "First");
    REQUIRE(scenes().start(Ref<SceneFile>{first}));
    const NodeId levelId = scenes().current()->id();
    game.advance(kFrame);

    g_events.clear();
    scenes().reload();
    game.advance(kFrame);
    REQUIRE(scenes().current());
    CHECK(scenes().current()->id() == levelId);
    CHECK(g_events == std::vector<std::string>{"stop Child", "stop First"});

    const Node* level = scenes().current();
    scenes().load(Ref<SceneFile>{ResourceId{12345}});
    game.advance(kFrame);
    CHECK(scenes().current() == level);
    CHECK(scenes().currentScene().id == first);

    // Начать с файла, которого нет, нельзя; дерево не тронуто.
    CHECK_FALSE(scenes().start(Ref<SceneFile>{ResourceId{12345}}));
    CHECK(scenes().current() == level);
}

namespace {

struct Progress {
    int level = 1;
    float health = 100.0f;
    std::string name;
};

// Та же запись в новой версии игры: поле добавили.
struct ProgressV2 {
    int level = 1;
    float health = 100.0f;
    std::string name;
    int coins = 7;
};

} // namespace

YQLORA_RECORD(
    Progress,
    field("level", &Progress::level),
    field("health", &Progress::health),
    field("name", &Progress::name)
)

YQLORA_RECORD(
    ProgressV2,
    field("level", &ProgressV2::level),
    field("health", &ProgressV2::health),
    field("name", &ProgressV2::name),
    field("coins", &ProgressV2::coins)
)

TEST_CASE("SaveData: a record and a text are written and read back, slots are listed")
{
    const fs::path folder = test::freshDirectory("save_data") / "saves";
    SaveData saves;
    CHECK_FALSE(saves.write("slot1", Progress{}));
    saves.setFolder(folder);

    REQUIRE(saves.write("slot1", Progress{.level = 3, .health = 42.5f, .name = "Hero"}));
    const auto progress = saves.read<Progress>("slot1");
    REQUIRE(progress);
    CHECK(progress->level == 3);
    CHECK(progress->health == doctest::Approx(42.5f));
    CHECK(progress->name == "Hero");

    // Новая версия записи читает старое сохранение: новое поле по умолчанию.
    const auto upgraded = saves.read<ProgressV2>("slot1");
    REQUIRE(upgraded);
    CHECK(upgraded->level == 3);
    CHECK(upgraded->coins == 7);

    REQUIRE(saves.writeText("options", "{\"volume\": 0.5}"));
    CHECK(saves.readText("options") == "{\"volume\": 0.5}");
    CHECK(saves.slots() == std::vector<std::string>{"options", "slot1"});
    CHECK(saves.exists("slot1"));
    CHECK_FALSE(saves.exists("missing"));
    CHECK_FALSE(saves.read<Progress>("missing"));

    CHECK(saves.remove("options"));
    CHECK_FALSE(saves.exists("options"));
    CHECK_FALSE(saves.remove("options"));
}

TEST_CASE("SaveData: a slot name never leaves the folder")
{
    SaveData saves;
    saves.setFolder(test::freshDirectory("save_data_names"));
    CHECK(SaveData::validSlot("slot_1-a"));
    CHECK_FALSE(SaveData::validSlot(""));
    CHECK_FALSE(SaveData::validSlot("../escape"));
    CHECK_FALSE(SaveData::validSlot("a/b"));
    CHECK_FALSE(SaveData::validSlot("con.save"));
    CHECK_FALSE(SaveData::validSlot(std::string(65, 'a')));
    CHECK_FALSE(saves.writeText("../escape", "x"));
    CHECK_FALSE(saves.exists("../escape"));
}

TEST_CASE("SaveData: an interrupted write leaves the old save")
{
    const fs::path folder = test::freshDirectory("save_data_interrupted");
    SaveData saves;
    saves.setFolder(folder);
    Progress saved;
    saved.level = 2;
    REQUIRE(saves.write("slot", saved));

    // Временный файл записи занят папкой: запись обрывается до замены.
    std::string temporary = "slot";
    temporary += kSaveFileExtension;
    temporary += ".tmp";
    fs::create_directories(folder / temporary / "busy");
    Progress next;
    next.level = 5;
    CHECK_FALSE(saves.write("slot", next));
    fs::remove_all(folder / temporary);

    // Обрыв посреди записи оставляет недописанный временный файл.
    std::ofstream(folder / temporary) << "{\"level\": 9";
    const auto kept = saves.read<Progress>("slot");
    REQUIRE(kept);
    CHECK(kept->level == 2);
    CHECK(saves.slots() == std::vector<std::string>{"slot"});
}

TEST_CASE_FIXTURE(Fixture, "Scenes: loadAsync reads a level of 50 textures while frames run, the progress goes to 1")
{
    const ResourceId first = writeTree("First.yscene", "First");
    std::vector<ResourceId> pictures;
    const ResourceId big = writeGallery(pictures);
    REQUIRE(scenes().start(Ref<SceneFile>{first}));

    scenes().loadAsync(Ref<SceneFile>{big});
    CHECK(scenes().loading());
    CHECK(scenes().loadProgress() == 0.0f);
    std::vector<float> progress;
    const auto deadline = std::chrono::steady_clock::now() + kLoadTimeout;
    while (scenes().loading() && beforeTimeout(deadline)) {
        // Пока читается, идёт прежний уровень.
        REQUIRE(scenes().current());
        CHECK(scenes().current()->name() == "First");
        game.advance(kFrame);
        progress.push_back(scenes().loadProgress());
    }
    CHECK_FALSE(scenes().loading());
    CHECK(progress.size() > 1);
    CHECK(std::ranges::is_sorted(progress));
    CHECK(progress.back() == 1.0f);
    REQUIRE(scenes().current());
    CHECK(scenes().current()->name() == "Big");
    CHECK(scenes().currentScene().id == big);
    // Текстуры прочитаны до смены уровня.
    ResourceCache& cache = services.resources();
    CHECK(std::ranges::all_of(pictures, [&](ResourceId id) {
        return cache.isLoaded(*project->resources().path(id));
    }));
}

TEST_CASE_FIXTURE(Fixture, "Scenes: a switch during a background load cancels it, the loaded files stay")
{
    const ResourceId first = writeTree("First.yscene", "First");
    const ResourceId second = writeTree("Second.yscene", "Second");
    std::vector<ResourceId> pictures;
    const ResourceId big = writeGallery(pictures);
    REQUIRE(scenes().start(Ref<SceneFile>{first}));

    scenes().loadAsync(Ref<SceneFile>{big});
    game.advance(kFrame);
    scenes().load(Ref<SceneFile>{second});
    CHECK_FALSE(scenes().loading());
    CHECK(scenes().loadProgress() == 1.0f);
    game.advance(kFrame);
    REQUIRE(scenes().current());
    CHECK(scenes().current()->name() == "Second");
    // Начатое чтение доходит и выкладывается, уровень не меняется.
    ResourceCache& cache = services.resources();
    const auto deadline = std::chrono::steady_clock::now() + kLoadTimeout;
    while (cache.loadsInFlight() != 0 && beforeTimeout(deadline)) {
        cache.publishLoaded();
        game.advance(kFrame);
    }
    CHECK(cache.loadsInFlight() == 0);
    CHECK(scenes().current()->name() == "Second");
}

TEST_CASE_FIXTURE(Fixture, "Scenes: loadAsync of a level whose resources are loaded switches after one frame")
{
    const ResourceId first = writeTree("First.yscene", "First");
    const ResourceId second = writeTree("Second.yscene", "Second");
    REQUIRE(scenes().start(Ref<SceneFile>{first}));
    // Файл уже прочитан: ждать нечего.
    REQUIRE(services.resources().find<SceneData>(second));
    scenes().loadAsync(Ref<SceneFile>{second});
    game.advance(kFrame);
    CHECK_FALSE(scenes().loading());
    REQUIRE(scenes().current());
    CHECK(scenes().current()->name() == "Second");
}
