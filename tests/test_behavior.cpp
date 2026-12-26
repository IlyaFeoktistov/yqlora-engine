#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/ai/BehaviorNodes.hpp>
#include <yqlora/ai/BehaviorSystem.hpp>
#include <yqlora/ai/BehaviorTree.hpp>
#include <yqlora/ai/BehaviorTreeFile.hpp>
#include <yqlora/ai/Blackboard.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/LogSubscription.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>
#include <atomic>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kSuccess = 0;
constexpr int kFailure = 1;
constexpr int kRunning = 2;

// Лист теста: итог берёт из целого ключа result (0 - удача, 1 - неудача,
// 2 - выполняется), тики и прерывания считает в ключах ticks и aborts.
class Probe final : public BehaviorLeaf {
public:
    YQLORA_TYPE(Probe, BehaviorLeaf)

    std::string result;
    std::string ticks;
    std::string aborts;

protected:
    BehaviorStatus tick(BehaviorContext& context) override
    {
        count(context.blackboard, ticks);

        return static_cast<BehaviorStatus>(context.blackboard.value<int>(result));
    }

    void onAbort(BehaviorContext& context) override
    {
        count(context.blackboard, aborts);
    }

private:
    static void count(Blackboard& blackboard, const std::string& key)
    {
        if (!key.empty()) {
            blackboard.set(key, blackboard.value<int>(key) + 1);
        }
    }
};

static_assert(static_cast<int>(BehaviorStatus::Success) == kSuccess);
static_assert(static_cast<int>(BehaviorStatus::Failure) == kFailure);
static_assert(static_cast<int>(BehaviorStatus::Running) == kRunning);

struct Registry : test::EngineRegistry {
    Registry()
    {
        ModuleScope scope(*this, "test");
        registerBehaviorNode<Probe>()
            .property("result", &Probe::result, PropertyHint::BlackboardKey)
            .property("ticks", &Probe::ticks, PropertyHint::BlackboardKey)
            .property("aborts", &Probe::aborts, PropertyHint::BlackboardKey);
    }
};

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    // Лист name: итог в ключе name, тики в nameTicks, прерывания в nameAborts.
    BehaviorNodeData probe(const std::string& name, int result)
    {
        keys.push_back({name, result});
        keys.push_back({name + "Ticks", 0});
        keys.push_back({name + "Aborts", 0});
        Probe node;
        node.result = name;
        node.ticks = name + "Ticks";
        node.aborts = name + "Aborts";

        return behaviorNodeData(registry, node);
    }

    template <typename T>
    BehaviorNodeData node(std::vector<BehaviorNodeData> children, const T& prototype = T{})
    {
        return behaviorNodeData(registry, prototype, std::move(children));
    }

    // Строит дерево с корнем root и ключами, объявленными листьями.
    void build(BehaviorNodeData root)
    {
        tree.keys = keys;
        tree.root = std::move(root);
        std::string error;
        built = buildBehaviorTree(registry, tree, error);
        INFO(error);
        REQUIRE(built);
        declareBlackboardKeys(blackboard, tree);
    }

    BehaviorStatus tick()
    {
        time += 0.1;
        BehaviorContext context{*scene.root(), scene, blackboard, 0.1f, time};

        return built->run(context);
    }

    int value(const std::string& key) const
    {
        return blackboard.value<int>(key);
    }

    Registry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    std::vector<BlackboardKey> keys;
    BehaviorTreeData tree;
    std::unique_ptr<BehaviorNode> built;
    Blackboard blackboard;
    double time = 0.0;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Behaviour: a sequence stops at the first failure, a selector at the first success")
{
    SUBCASE("Sequence")
    {
        build(node<behavior::Sequence>({probe("a", kSuccess), probe("b", kFailure), probe("c", kSuccess)}));
        CHECK(tick() == BehaviorStatus::Failure);
        CHECK(value("aTicks") == 1);
        CHECK(value("bTicks") == 1);
        CHECK(value("cTicks") == 0);
    }
    SUBCASE("Selector")
    {
        build(node<behavior::Selector>({probe("a", kFailure), probe("b", kSuccess), probe("c", kSuccess)}));
        CHECK(tick() == BehaviorStatus::Success);
        CHECK(value("bTicks") == 1);
        CHECK(value("cTicks") == 0);
    }
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: a running leaf resumes next tick, the leaves before it are not repeated")
{
    build(node<behavior::Sequence>({probe("a", kSuccess), probe("b", kRunning)}));
    CHECK(tick() == BehaviorStatus::Running);
    CHECK(tick() == BehaviorStatus::Running);
    CHECK(value("aTicks") == 1);
    CHECK(value("bTicks") == 2);
    REQUIRE(built->runningLeaf());
    CHECK(built->runningLeaf() == built->children()[1].get());

    blackboard.set("b", kSuccess);
    CHECK(tick() == BehaviorStatus::Success);
    CHECK(built->runningLeaf() == nullptr);
    // Новый проход начинается с начала.
    blackboard.set("b", kRunning);
    CHECK(tick() == BehaviorStatus::Running);
    CHECK(value("aTicks") == 2);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: a condition aborts its running branch when the value changes")
{
    keys.push_back({"alert", true});
    behavior::Condition condition;
    condition.key = "alert";
    build(node<behavior::Condition>({probe("chase", kRunning)}, condition));
    CHECK(tick() == BehaviorStatus::Running);

    blackboard.set("alert", false);
    CHECK(tick() == BehaviorStatus::Failure);
    CHECK(value("chaseAborts") == 1);
    CHECK(value("chaseTicks") == 1);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: a selector of guarded branches switches to a higher branch and aborts the lower")
{
    keys.push_back({"enemy", false});
    behavior::Condition seen;
    seen.key = "enemy";
    build(
        node<behavior::Selector>(
            {node<behavior::Condition>({probe("chase", kRunning)}, seen), probe("patrol", kRunning)}
        )
    );
    CHECK(tick() == BehaviorStatus::Running);
    CHECK(value("patrolTicks") == 1);

    blackboard.set("enemy", true);
    CHECK(tick() == BehaviorStatus::Running);
    CHECK(value("chaseTicks") == 1);
    CHECK(value("patrolAborts") == 1);
    CHECK(value("patrolTicks") == 1);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: decorators invert, repeat, rest and limit time")
{
    SUBCASE("Invert")
    {
        build(node<behavior::Invert>({probe("a", kSuccess)}));
        CHECK(tick() == BehaviorStatus::Failure);
    }
    SUBCASE("Repeat counts successes, one pass a tick")
    {
        behavior::Repeat repeat;
        repeat.count = 3;
        build(node<behavior::Repeat>({probe("a", kSuccess)}, repeat));
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Success);
        CHECK(value("aTicks") == 3);
    }
    SUBCASE("Cooldown fails without running its child while resting")
    {
        behavior::Cooldown cooldown;
        cooldown.seconds = 0.25f;
        build(node<behavior::Cooldown>({probe("a", kSuccess)}, cooldown));
        CHECK(tick() == BehaviorStatus::Success);
        CHECK(tick() == BehaviorStatus::Failure);
        CHECK(tick() == BehaviorStatus::Failure);
        CHECK(tick() == BehaviorStatus::Success);
        CHECK(value("aTicks") == 2);
    }
    SUBCASE("TimeLimit stops a child that runs too long")
    {
        behavior::TimeLimit limit;
        limit.seconds = 0.25f;
        build(node<behavior::TimeLimit>({probe("a", kRunning)}, limit));
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Failure);
        CHECK(value("aAborts") == 1);
    }
    SUBCASE("Parallel Any succeeds at the first success and aborts the rest")
    {
        behavior::Parallel parallel;
        parallel.succeedWhen = behavior::ParallelSuccess::Any;
        build(node<behavior::Parallel>({probe("a", kRunning), probe("b", kSuccess)}, parallel));
        CHECK(tick() == BehaviorStatus::Success);
        CHECK(value("aAborts") == 1);
    }
    SUBCASE("Parallel All runs every child each tick")
    {
        build(node<behavior::Parallel>({probe("a", kRunning), probe("b", kRunning)}));
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(tick() == BehaviorStatus::Running);
        CHECK(value("aTicks") == 2);
        CHECK(value("bTicks") == 2);
        blackboard.set("b", kFailure);
        CHECK(tick() == BehaviorStatus::Failure);
        CHECK(value("aAborts") == 1);
    }
}

TEST_CASE_FIXTURE(
    Fixture,
    "Behaviour: an undeclared key, a wrong child count and a non-node type are errors when building"
)
{
    std::string error;
    SUBCASE("Undeclared key")
    {
        behavior::Condition condition;
        condition.key = "alret";
        tree.root = node<behavior::Condition>({probe("a", kSuccess)}, condition);
        tree.keys = keys;
        CHECK_FALSE(buildBehaviorTree(registry, tree, error));
        CHECK(error.find("alret") != std::string::npos);
    }
    SUBCASE("A decorator with two children")
    {
        tree.root = node<behavior::Invert>({probe("a", kSuccess), probe("b", kSuccess)});
        tree.keys = keys;
        CHECK_FALSE(buildBehaviorTree(registry, tree, error));
        CHECK(error.find("Invert") != std::string::npos);
    }
    SUBCASE("A component type")
    {
        tree.root = BehaviorNodeData{.type = "BehaviorAgent", .fields = "{}", .children = {}};
        CHECK_FALSE(buildBehaviorTree(registry, tree, error));
    }
    SUBCASE("A key declared twice")
    {
        tree.keys = {{"a", 0}, {"a", 1}};
        tree.root = node<behavior::Sequence>({probe("b", kSuccess)});
        tree.keys.insert(tree.keys.end(), keys.begin(), keys.end());
        CHECK_FALSE(buildBehaviorTree(registry, tree, error));
    }
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: an unknown node type is kept in the file and fails at run time with one message")
{
    const auto document = nlohmann::json::parse(R"({
        "version": 1,
        "keys": [{"name": "speed", "type": "Float", "value": 2.5}],
        "root": {"type": "Sequence", "fields": {}, "children": [
            {"type": "FutureLeaf", "fields": {"power": 9000, "mode": "fast"}}
        ]}
    })");
    std::string error;
    auto read = behaviorTreeFromJson(document, error);
    INFO(error);
    REQUIRE(read);
    REQUIRE(read->keys.size() == 1);
    CHECK(read->keys[0].value == PropertyValue(2.5f));

    // Записанный обратно файл хранит неизвестный узел как был.
    auto again = behaviorTreeFromJson(behaviorTreeToJson(*read), error);
    REQUIRE(again);
    CHECK(*again == *read);
    CHECK(nlohmann::json::parse(again->root->children[0].fields) == document["root"]["children"][0]["fields"]);

    std::atomic<int> warnings = 0;
    const log::Subscription subscription = log::subscribe([&](log::Level level, std::string_view message) {
        if (level == log::Level::Warning && message.find("FutureLeaf") != std::string_view::npos) {
            ++warnings;
        }
    });
    tree = *read;
    built = buildBehaviorTree(registry, tree, error);
    REQUIRE(built);
    declareBlackboardKeys(blackboard, tree);
    CHECK(tick() == BehaviorStatus::Failure);
    CHECK(tick() == BehaviorStatus::Failure);
    CHECK(warnings == 1);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: 100 agents at 10 decisions a second tick about 17 a frame at 60 frames")
{
    build(node<behavior::Sequence>({probe("a", kRunning)}));
    const ResourceId id = services.resources().addRuntime(tree);
    constexpr int kAgents = 100;
    for (int i = 0; i < kAgents; ++i) {
        auto& agent = scene.root()->addChild<Node3D>("Agent " + std::to_string(i)).addComponent<BehaviorAgent>();
        agent.tree = {id};
    }
    scene.advance(kFrame);

    auto& system = *scene.system<BehaviorSystem>();
    int total = 0;
    int most = 0;
    int fewest = kAgents;
    constexpr int kFrames = 60;
    for (int frame = 0; frame < kFrames; ++frame) {
        scene.advance(kFrame);
        total += system.lastFrameTicks();
        most = std::max(most, system.lastFrameTicks());
        fewest = std::min(fewest, system.lastFrameTicks());
    }
    CHECK(total == doctest::Approx(kAgents * 10).epsilon(0.05));
    CHECK(most <= 20);
    CHECK(fewest >= 13);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour: an agent declares the keys of its tree, reports the end and restarts")
{
    build(node<behavior::Sequence>({probe("a", kSuccess)}));
    tree.keys.push_back({"target", Vec3(1.0f, 2.0f, 3.0f)});
    const ResourceId id = services.resources().addRuntime(tree);
    auto& agent = scene.root()->addChild<Node3D>("Agent").addComponent<BehaviorAgent>();
    agent.tree = {id};
    agent.loop = false;
    agent.tickRate = 60.0f;
    int finished = 0;
    bool succeeded = false;
    agent.onTreeFinished
        .connect(
            agent,
            [&](bool success) {
                ++finished;
                succeeded = success;
            }
        )
        .release();

    CHECK(agent.blackboard().value<Vec3>("target") == Vec3(1.0f, 2.0f, 3.0f));
    CHECK_FALSE(agent.blackboard().set("target", 5));
    CHECK_FALSE(agent.blackboard().set("tagret", Vec3(0.0f)));
    REQUIRE(agent.blackboard().set("target", Vec3(0.0f)));

    for (int i = 0; i < 10; ++i) {
        scene.advance(kFrame);
    }
    CHECK(finished == 1);
    CHECK(succeeded);
    CHECK(agent.blackboard().value<int>("aTicks") == 1);

    agent.restart();
    CHECK(agent.blackboard().value<Vec3>("target") == Vec3(1.0f, 2.0f, 3.0f));
    for (int i = 0; i < 10; ++i) {
        scene.advance(kFrame);
    }
    CHECK(finished == 2);
}

TEST_CASE("Behaviour: node types of a game module go away with it")
{
    Registry registry;
    REQUIRE(registry.find("Probe"));
    CHECK(registry.removeModule("test") == 1);
    CHECK_FALSE(registry.find("Probe"));
    CHECK(registry.find("Sequence"));
}
