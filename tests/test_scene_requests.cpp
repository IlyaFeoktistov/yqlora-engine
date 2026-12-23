#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/SaveData.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/GeneralSettings.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/reflection/Record.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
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

struct Fixture {
    Fixture()
    {
        g_events.clear();
        g_seen = {};
        registry.registerComponent<Probe>();
        registry.registerComponent<Switcher>();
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
