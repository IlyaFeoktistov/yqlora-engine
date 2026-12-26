#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/ai/BehaviorNodes.hpp>
#include <yqlora/ai/BehaviorTree.hpp>
#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/NavigationBake.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/navigation/NavigationMeshData.hpp>
#include <yqlora/navigation/NavigationRegion3D.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceDatabase.hpp>
#include <yqlora/resource/ResourceReferences.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Лист игры, зарегистрированный из кода: считает свои тики в ключе count.
class Shout final : public BehaviorLeaf {
public:
    YQLORA_TYPE(Shout, BehaviorLeaf)

    std::string count;

protected:
    BehaviorStatus tick(BehaviorContext& context) override
    {
        context.blackboard.set(count, context.blackboard.value<int>(count) + 1);

        return BehaviorStatus::Success;
    }
};

struct Registry : test::EngineRegistry {
    Registry()
    {
        ModuleScope scope(*this, "game");
        registerBehaviorNode<Shout>().property("count", &Shout::count, PropertyHint::BlackboardKey);
    }
};

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        auto& region = scene.root()->addChild<NavigationRegion3D>("Region");
        auto& floor = region.addChild<Node3D>("Floor");
        floor.transform().setPosition({0.0f, -0.1f, 0.0f});
        floor.addComponent<BoxCollider>().setSize({20.0f, 0.2f, 20.0f});
        scene.advance(kFrame);
        std::string error;
        auto map = bakeNavigation(scene, region, error);
        INFO(error);
        REQUIRE(map);
        region.map = {services.resources().addRuntime(*map)};
        body = &scene.root()->addChild<Node3D>("Walker");
        navigation = &body->addComponent<NavigationAgent>();
        agent = &body->addComponent<BehaviorAgent>();
        agent->loop = false;
        agent->tickRate = kMaxBehaviorTickRate;
        agent->onTreeFinished
            .connect(
                *agent,
                [this](bool success) {
                    finished = success;
                }
            )
            .release();
    }

    template <typename T>
    BehaviorNodeData node(const T& prototype, std::vector<BehaviorNodeData> children = {})
    {
        return behaviorNodeData(registry, prototype, std::move(children));
    }

    void use(BehaviorNodeData root, std::vector<BlackboardKey> keys)
    {
        BehaviorTreeData tree;
        tree.keys = std::move(keys);
        tree.root = std::move(root);
        agent->tree = {services.resources().addRuntime(std::move(tree))};
        // Доска строит дерево: так ошибка файла видна здесь, а не тишиной в кадрах.
        agent->blackboard();
        REQUIRE(agent->root());
    }

    // Кадры, пока дерево не закончится, но не дольше seconds.
    void runUntilFinished(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame) && !finished; ++i) {
            scene.advance(kFrame);
        }
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame); ++i) {
            scene.advance(kFrame);
        }
    }

    Registry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* body = nullptr;
    NavigationAgent* navigation = nullptr;
    BehaviorAgent* agent = nullptr;
    std::optional<bool> finished;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: MoveTo runs while the agent walks and succeeds on arrival")
{
    behavior::MoveTo move;
    move.target = "goal";
    use(node(move), {{"goal", Vec3(5.0f, 0.0f, 0.0f)}});
    run(0.5f);
    CHECK_FALSE(finished);
    CHECK(agent->runningNode() == agent->root());
    CHECK(navigation->isMoving());

    runUntilFinished(10.0f);
    REQUIRE(finished);
    CHECK(*finished);
    CHECK(glm::length(body->worldPosition() - Vec3(5.0f, 0.0f, 0.0f)) < 0.5f);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: MoveTo fails without a path, its abort stops the agent")
{
    behavior::MoveTo move;
    move.target = "goal";
    SUBCASE("No path")
    {
        use(node(move), {{"goal", Vec3(100.0f, 0.0f, 0.0f)}});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK_FALSE(*finished);
    }
    SUBCASE("Aborted by a condition")
    {
        behavior::Condition go;
        go.key = "go";
        use(node(go, {node(move)}), {{"goal", Vec3(8.0f, 0.0f, 0.0f)}, {"go", true}});
        run(0.5f);
        CHECK(navigation->isMoving());
        agent->blackboard().set("go", false);
        run(0.2f);
        CHECK_FALSE(navigation->isMoving());
    }
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: MoveTo follows a node that moves")
{
    auto& target = scene.root()->addChild<Node3D>("Carrot");
    target.transform().setPosition({4.0f, 0.0f, 0.0f});
    behavior::MoveTo move;
    move.target = "carrot";
    use(node(move), {{"carrot", NodeRef{target.id()}}});
    run(0.3f);
    target.transform().setPosition({0.0f, 0.0f, 6.0f});
    runUntilFinished(10.0f);
    REQUIRE(finished);
    CHECK(glm::length(body->worldPosition() - Vec3(0.0f, 0.0f, 6.0f)) < 0.5f);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: Flee gets the distance away from the threat")
{
    behavior::Flee flee;
    flee.from = "threat";
    flee.distance = 5.0f;
    use(node(flee), {{"threat", Vec3(1.0f, 0.0f, 0.0f)}});
    runUntilFinished(10.0f);
    REQUIRE(finished);
    CHECK(*finished);
    CHECK(glm::length(body->worldPosition() - Vec3(1.0f, 0.0f, 0.0f)) > 4.5f);
    CHECK(body->worldPosition().x < 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: CallMethod calls a method of a component and returns its bool")
{
    behavior::CallMethod call;
    call.component = "NavigationAgent";
    SUBCASE("A bool answer no is a failure, the answer goes to the blackboard")
    {
        call.method = "isMoving";
        call.result = "moving";
        use(node(call), {{"moving", true}});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK_FALSE(*finished);
        CHECK_FALSE(agent->blackboard().value<bool>("moving", true));
    }
    SUBCASE("An argument from the blackboard")
    {
        call.method = "setDestination";
        call.argument = "goal";
        use(node(call), {{"goal", Vec3(3.0f, 0.0f, 0.0f)}});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK(*finished);
        CHECK(navigation->destination() == Vec3(3.0f, 0.0f, 0.0f));
    }
    SUBCASE("No such method")
    {
        call.method = "fly";
        use(node(call), {});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK_FALSE(*finished);
    }
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: a game's leaf registered from code runs")
{
    Shout shout;
    shout.count = "shouts";
    use(node(behavior::Sequence{}, {node(shout), node(shout)}), {{"shouts", 0}});
    runUntilFinished(1.0f);
    REQUIRE(finished);
    CHECK(agent->blackboard().value<int>("shouts") == 2);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: Wait waits, LookAt turns smoothly, SetValue reads the type of its key")
{
    SUBCASE("Wait")
    {
        behavior::Wait wait;
        wait.seconds = 0.5f;
        use(node(wait), {});
        run(0.3f);
        CHECK_FALSE(finished);
        runUntilFinished(1.0f);
        CHECK(finished);
    }
    SUBCASE("LookAt")
    {
        behavior::LookAt look;
        look.target = "point";
        look.turnSpeed = 90.0f;
        // Точка сбоку: поворот на 90 градусов за секунду, не сразу.
        const Vec3 side = body->worldRight() * 5.0f;
        use(node(look), {{"point", side}});
        // Первый тик запускает лист, дальше решения раз в секунду, а поворот идёт каждый кадр.
        scene.advance(kFrame);
        REQUIRE(agent->runningNode());
        agent->tickRate = kMinBehaviorTickRate;
        run(0.5f);
        const float halfway = glm::degrees(std::acos(glm::dot(body->worldForward(), glm::normalize(side))));
        CHECK(halfway == doctest::Approx(45.0f).epsilon(0.2));
        runUntilFinished(3.0f);
        REQUIRE(finished);
        CHECK(glm::dot(body->worldForward(), glm::normalize(side)) > 0.99f);
    }
    SUBCASE("SetValue")
    {
        behavior::SetValue number;
        number.key = "speed";
        number.value = "2.5";
        behavior::SetValue point;
        point.key = "point";
        point.value = "1 2 3";
        behavior::SetValue copy;
        copy.key = "speed2";
        copy.copyFrom = "speed";
        use(node(behavior::Sequence{}, {node(number), node(point), node(copy)}),
            {{"speed", 0.0f}, {"speed2", 0.0f}, {"point", Vec3(0.0f)}});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK(*finished);
        CHECK(agent->blackboard().value<float>("speed2") == 2.5f);
        CHECK(agent->blackboard().value<Vec3>("point") == Vec3(1.0f, 2.0f, 3.0f));
    }
    SUBCASE("SetValue fails on a value of another type")
    {
        behavior::SetValue wrong;
        wrong.key = "count";
        wrong.value = "many";
        use(node(wrong), {{"count", 0}});
        runUntilFinished(1.0f);
        REQUIRE(finished);
        CHECK_FALSE(*finished);
    }
}

TEST_CASE_FIXTURE(Fixture, "Behaviour leaves: PlayAnimation runs until the animation has played once")
{
    auto& player = body->addComponent<AnimationPlayer>();
    AnimationData clip;
    clip.length = 0.5f;
    const Ref<AnimationData> animation = addRuntimeAnimation(services, clip);
    behavior::PlayAnimation play;
    play.animation = animation;
    use(node(play), {});
    run(0.2f);
    CHECK_FALSE(finished);
    CHECK(player.current() == animation);
    runUntilFinished(1.0f);
    CHECK(finished);

    // Дерево ссылается на анимацию: сборка игры возьмёт её с собой.
    ResourceReferences references;
    addEngineResourceReferences(references);
    const ReferenceFinder finder = references.find(kinds::kBehaviorTree);
    REQUIRE(finder);
    const auto* tree = services.resources().get<BehaviorTreeData>(agent->tree.id).data;
    REQUIRE(tree);
    const std::filesystem::path directory = test::freshDirectory("behaviour-references");
    REQUIRE(Project::create(directory, "Game", registry));
    const std::optional<Project> project(*Project::open(directory, registry));
    std::vector<ResourceId> found;
    finder(tree, {services.resources(), project->resources(), registry}, found);
    CHECK(std::ranges::find(found, animation.id) != found.end());
}
