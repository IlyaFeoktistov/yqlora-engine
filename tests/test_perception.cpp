#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/ai/AiSettings.hpp>
#include <yqlora/ai/AiWorld.hpp>
#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/ai/BehaviorTree.hpp>
#include <yqlora/ai/Perceivable.hpp>
#include <yqlora/ai/Perception.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <optional>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Наблюдатель в начале координат смотрит вдоль -Z (вперёд узла).
struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        auto& guard = scene.root()->addChild<Node3D>("Guard");
        perception = &guard.addComponent<Perception>();
        perception->onSeen
            .connect(
                *perception,
                [this](NodeRef) {
                    ++seen;
                }
            )
            .release();
        perception->onLost
            .connect(
                *perception,
                [this](NodeRef) {
                    ++lost;
                }
            )
            .release();
        perception->onHeard
            .connect(
                *perception,
                [this](Vec3 position, NodeRef) {
                    heard = position;
                }
            )
            .release();
        auto& player = scene.root()->addChild<Node3D>("Player");
        target = &player;
        perceivable = &player.addComponent<Perceivable>();
    }

    void place(const Vec3& position)
    {
        target->transform().setPosition(position);
    }

    void wall(const Vec3& center)
    {
        auto& node = scene.root()->addChild<Node3D>("Wall");
        node.transform().setPosition(center);
        node.addComponent<BoxCollider>().setSize({6.0f, 4.0f, 0.2f});
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame); ++i) {
            scene.advance(kFrame);
        }
    }

    NodeRef targetRef() const
    {
        return {target->id()};
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Perception* perception = nullptr;
    Perceivable* perceivable = nullptr;
    Node3D* target = nullptr;
    int seen = 0;
    int lost = 0;
    std::optional<Vec3> heard;
};

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "Perception: a target in the cone and in range is seen, behind a wall or outside the angle not"
)
{
    SUBCASE("In the cone")
    {
        place({1.0f, 0.0f, -8.0f});
        run(0.5f);
        CHECK(perception->canSee(targetRef()));
        CHECK(perception->visibleTargets() == std::vector<NodeRef>{targetRef()});
        CHECK(seen == 1);
    }
    SUBCASE("Out of range")
    {
        place({0.0f, 0.0f, -20.0f});
        run(0.5f);
        CHECK_FALSE(perception->canSee(targetRef()));
    }
    SUBCASE("Behind a wall")
    {
        place({0.0f, 0.0f, -8.0f});
        wall({0.0f, 1.0f, -4.0f});
        run(0.5f);
        CHECK_FALSE(perception->canSee(targetRef()));
        CHECK(seen == 0);
    }
    SUBCASE("Outside the angle")
    {
        place({8.0f, 0.0f, 1.0f});
        run(0.5f);
        CHECK_FALSE(perception->canSee(targetRef()));
    }
}

TEST_CASE_FIXTURE(Fixture, "Perception: a target at the edge of view is noticed later than one in front")
{
    perception->noticeSeconds = 0.5f;
    // Почти на краю поля зрения в 120 градусов: под углом около 55 градусов.
    place({7.0f, 0.0f, -5.0f});
    run(0.8f);
    CHECK_FALSE(perception->canSee(targetRef()));
    run(1.0f);
    CHECK(perception->canSee(targetRef()));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Perception: the last known position stays after losing sight and is forgotten after the memory"
)
{
    perception->memorySeconds = 1.0f;
    place({0.0f, 0.0f, -6.0f});
    run(0.5f);
    REQUIRE(perception->canSee(targetRef()));
    // Ушёл за спину.
    place({0.0f, 0.0f, 6.0f});
    run(0.3f);
    CHECK_FALSE(perception->canSee(targetRef()));
    CHECK(lost == 1);
    CHECK(perception->remembers(targetRef()));
    CHECK(perception->lastKnownPosition(targetRef()) == Vec3(0.0f, 0.0f, -6.0f));
    run(1.2f);
    CHECK_FALSE(perception->remembers(targetRef()));
}

TEST_CASE_FIXTURE(Fixture, "Perception: a noise louder than the distance is heard, through a wall only if loud enough")
{
    AiWorld& ai = *scene.system<AiWorld>();
    const Vec3 noise{0.0f, 1.6f, 8.0f};
    SUBCASE("Open air")
    {
        scene.advance(kFrame);
        ai.noise(noise, 7.0f);
        CHECK_FALSE(heard);
        ai.noise(noise, 9.0f);
        REQUIRE(heard);
        CHECK(*heard == noise);
    }
    SUBCASE("Through a wall")
    {
        wall({0.0f, 1.0f, 4.0f});
        scene.advance(kFrame);
        ai.noise(noise, 9.0f);
        CHECK_FALSE(heard);
        ai.noise(noise, 17.0f);
        CHECK(heard);
    }
}

TEST_CASE_FIXTURE(Fixture, "Perception: what it perceives goes to the blackboard of the behaviour agent")
{
    BehaviorTreeData tree;
    tree.keys = {{"target", NodeRef{}}, {"lastSeen", Vec3(0.0f)}, {"heard", Vec3(0.0f)}};
    behavior::Wait wait;
    wait.seconds = 100.0f;
    tree.root = behaviorNodeData(registry, wait);
    auto& agent = perception->owner()->addComponent<BehaviorAgent>();
    agent.tree = {services.resources().addRuntime(tree)};
    perception->targetKey = "target";
    perception->lastKnownKey = "lastSeen";
    perception->heardKey = "heard";
    // Без фракций цель нейтральна: следить за нейтральными.
    perception->targetAttitude = Attitude::Neutral;

    place({0.0f, 0.0f, -6.0f});
    run(0.5f);
    CHECK(agent.blackboard().value<NodeRef>("target") == targetRef());
    place({0.0f, 0.0f, 6.0f});
    run(0.3f);
    CHECK(agent.blackboard().value<NodeRef>("target") == NodeRef{});
    CHECK(agent.blackboard().value<Vec3>("lastSeen") == Vec3(0.0f, 0.0f, -6.0f));
    scene.system<AiWorld>()->noise({2.0f, 0.0f, 2.0f}, 10.0f);
    CHECK(agent.blackboard().value<Vec3>("heard") == Vec3(2.0f, 0.0f, 2.0f));
}

TEST_CASE("Perception: factions - a friendly faction is reported as friendly")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    const std::filesystem::path directory = test::freshDirectory("factions");
    REQUIRE(Project::create(directory, "Game", registry));
    std::optional<Project> project(*Project::open(directory, registry));
    services.setProject(&*project);
    auto& ai = project->settings().get<AiSettings>();
    ai.factions = {"Village", "Wolves", "Traders"};
    ai.attitudes = {{"Village", "Wolves", Attitude::Hostile}, {"Traders", "Village", Attitude::Friendly}};

    CHECK(ai.attitude("Wolves", "Village") == Attitude::Hostile);
    CHECK(ai.attitude("Village", "Traders") == Attitude::Friendly);
    CHECK(ai.attitude("Wolves", "Traders") == Attitude::Neutral);
    CHECK(ai.attitude("Wolves", "Wolves") == Attitude::Friendly);
    CHECK(ai.attitude("", "Wolves") == Attitude::Neutral);

    // Таблица в настройках: отношение по умолчанию строки не оставляет.
    ai.setAttitude("Wolves", "Traders", Attitude::Hostile);
    CHECK(ai.attitude("Traders", "Wolves") == Attitude::Hostile);
    CHECK(ai.attitudes.size() == 3);
    ai.setAttitude("Traders", "Wolves", Attitude::Neutral);
    CHECK(ai.attitudes.size() == 2);
    ai.setAttitude("Village", "Wolves", Attitude::Friendly);
    CHECK(ai.attitude("Wolves", "Village") == Attitude::Friendly);
    CHECK(ai.attitudes.size() == 2);
    ai.setAttitude("Village", "Wolves", Attitude::Hostile);

    Scene scene{services};
    scene.setPlaying(true);
    scene.createRoot<Node3D>("Root");
    auto& trader = scene.root()->addChild<Node3D>("Trader");
    auto& perception = trader.addComponent<Perception>();
    perception.faction = "Traders";
    auto& villager = scene.root()->addChild<Node3D>("Villager");
    villager.addComponent<Perceivable>().faction = "Village";
    CHECK(perception.attitudeTo({villager.id()}) == Attitude::Friendly);
    CHECK(scene.system<AiWorld>()->attitude("Village", "Wolves") == Attitude::Hostile);
}
