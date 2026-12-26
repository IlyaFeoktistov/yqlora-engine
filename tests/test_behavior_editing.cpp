#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/ai/BehaviorAgent.hpp>
#include <yqlora/ai/BehaviorLeaves.hpp>
#include <yqlora/ai/BehaviorNodes.hpp>
#include <yqlora/ai/BehaviorTreeFile.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/editor/BehaviorEditing.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ProjectFiles.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Дерево: Selector [Sequence [Wait a, Wait b], Wait c].
BehaviorTreeData sampleTree(const TypeRegistry& registry)
{
    behavior::Wait wait;
    BehaviorTreeData tree;
    tree.root = behaviorNodeData(
        registry,
        behavior::Selector{},
        {behaviorNodeData(
             registry,
             behavior::Sequence{},
             {behaviorNodeData(registry, wait), behaviorNodeData(registry, wait)}
         ),
         behaviorNodeData(registry, wait)}
    );
    // Поля в том виде, в каком их пишет файл: дерево из файла равно этому.
    tree.root->children[0].children[0].fields = nlohmann::json{{"seconds", 1.0f}}.dump();
    tree.root->children[0].children[1].fields = nlohmann::json{{"seconds", 2.0f}}.dump();
    tree.root->children[1].fields = nlohmann::json{{"seconds", 3.0f}}.dump();

    return tree;
}

float secondsOf(const BehaviorTreeData& tree, const BehaviorPath& path)
{
    const BehaviorNodeData* node = findBehaviorNode(tree, path);

    return node ? nlohmann::json::parse(node->fields).value("seconds", -1.0f) : -1.0f;
}

struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("behavior_editing"), "Game", serializer, error);
        REQUIRE_MESSAGE(created, error);
        directory = created->directory();
        REQUIRE(writeBehaviorTreeFile(directory / "guard.ybehavior", sampleTree(registry)));
        REQUIRE(session.open(*Project::open(directory, registry)));
        tree = session.project()->resources().id("guard.ybehavior");
        REQUIRE(tree != 0);
        editing().open(tree);
        REQUIRE(editing().data());
    }

    BehaviorEditing& editing()
    {
        return session.behaviorEditing();
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::filesystem::path directory;
    ResourceId tree = 0;
};

} // namespace

TEST_CASE("Behaviour editing: nodes are inserted, moved and removed by paths")
{
    test::EngineRegistry registry;
    BehaviorTreeData tree = sampleTree(registry);

    SUBCASE("A leaf takes no children, a composite does")
    {
        CHECK_FALSE(insertBehaviorNode(registry, tree, {1}, 0, behaviorNodeData(registry, behavior::Wait{})));
        const auto added = insertBehaviorNode(registry, tree, {0}, 1, behaviorNodeData(registry, behavior::Wait{}));
        REQUIRE(added);
        CHECK(*added == BehaviorPath{0, 1});
        CHECK(secondsOf(tree, {0, 2}) == 2.0f);
    }
    SUBCASE("Moving into another parent")
    {
        const auto moved = moveBehaviorNode(registry, tree, {1}, {0}, 0);
        REQUIRE(moved);
        CHECK(*moved == BehaviorPath{0, 0});
        CHECK(secondsOf(tree, {0, 0}) == 3.0f);
        CHECK(tree.root->children.size() == 1);
    }
    SUBCASE("Moving out of a parent before it: the path of the parent shifts")
    {
        const auto moved = moveBehaviorNode(registry, tree, {0, 1}, {}, 0);
        REQUIRE(moved);
        CHECK(*moved == BehaviorPath{0});
        CHECK(secondsOf(tree, {0}) == 2.0f);
        CHECK(secondsOf(tree, {1, 0}) == 1.0f);
    }
    SUBCASE("Reordering in the same parent")
    {
        const auto moved = moveBehaviorNode(registry, tree, {0, 0}, {0}, 2);
        REQUIRE(moved);
        CHECK(*moved == BehaviorPath{0, 1});
        CHECK(secondsOf(tree, {0, 0}) == 2.0f);
        CHECK(secondsOf(tree, {0, 1}) == 1.0f);
    }
    SUBCASE("Not into its own branch, not the root")
    {
        CHECK_FALSE(moveBehaviorNode(registry, tree, {0}, {0}, 0));
        CHECK_FALSE(moveBehaviorNode(registry, tree, {}, {0}, 0));
    }
    SUBCASE("Removing")
    {
        CHECK(removeBehaviorNode(tree, {0}));
        CHECK(secondsOf(tree, {0}) == 3.0f);
        CHECK(removeBehaviorNode(tree, {}));
        CHECK_FALSE(tree.root);
    }
}

TEST_CASE("Behaviour editing: renaming a key renames it in the fields that read it")
{
    test::EngineRegistry registry;
    BehaviorTreeData tree;
    tree.keys = {{"enemy", false}, {"other", 0}};
    behavior::Condition condition;
    condition.key = "enemy";
    tree.root = behaviorNodeData(registry, condition, {behaviorNodeData(registry, behavior::Wait{})});

    CHECK_FALSE(renameBlackboardKey(registry, tree, "enemy", "other"));
    REQUIRE(renameBlackboardKey(registry, tree, "enemy", "threat"));
    CHECK(tree.keys[0].name == "threat");
    CHECK(nlohmann::json::parse(tree.root->fields)["key"] == "threat");
    std::string error;
    CHECK(buildBehaviorTree(registry, tree, error));
}

TEST_CASE_FIXTURE(Fixture, "Behaviour editing: moving a node in the tree is undone and redone, saved on save")
{
    REQUIRE(editing().change([&](BehaviorTreeData& edited) {
        moveBehaviorNode(registry, edited, {1}, {0}, 0);
    }));
    CHECK(secondsOf(*editing().data(), {0, 0}) == 3.0f);
    CHECK(session.modified());

    REQUIRE(session.undo());
    CHECK(secondsOf(*editing().data(), {1}) == 3.0f);
    CHECK(*editing().data() == sampleTree(registry));
    REQUIRE(session.redo());
    CHECK(secondsOf(*editing().data(), {0, 0}) == 3.0f);

    REQUIRE(session.save());
    CHECK_FALSE(session.modified());
    std::string error;
    const auto written = behaviorTreeFromJson(*readJsonFile(directory / "guard.ybehavior"), error);
    REQUIRE(written);
    CHECK(*written == *editing().data());
}

TEST_CASE_FIXTURE(Fixture, "Behaviour editing: a field of a node is set and undone, drags merge into one step")
{
    REQUIRE(editing().setField({1}, "seconds", 4.0f, true));
    REQUIRE(editing().setField({1}, "seconds", 5.0f, true));
    session.finishEdit();
    CHECK(secondsOf(*editing().data(), {1}) == 5.0f);
    REQUIRE(session.undo());
    CHECK(secondsOf(*editing().data(), {1}) == 3.0f);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour editing: a node whose type disappears is shown as missing and kept")
{
    REQUIRE(editing().change([&](BehaviorTreeData& edited) {
        edited.root->children[1] = BehaviorNodeData{.type = "Gone", .fields = R"({"power": 3})", .children = {}};
    }));
    const BehaviorNodeData* gone = findBehaviorNode(*editing().data(), {1});
    REQUIRE(gone);
    CHECK(behaviorNodeMissing(registry, *gone));
    CHECK_FALSE(behaviorNodeMissing(registry, *findBehaviorNode(*editing().data(), {0})));
    CHECK_FALSE(acceptsChild(registry, *gone));

    // Правка другого узла и запись: недостающий узел остаётся как был.
    REQUIRE(editing().setField({0, 0}, "seconds", 7.0f, false));
    REQUIRE(session.save());
    std::string error;
    const auto written = behaviorTreeFromJson(*readJsonFile(directory / "guard.ybehavior"), error);
    REQUIRE(written);
    CHECK(written->root->children[1].type == "Gone");
    CHECK(nlohmann::json::parse(written->root->children[1].fields)["power"] == 3);
}

TEST_CASE_FIXTURE(Fixture, "Behaviour editing: the running branch reported to the panel matches the agent")
{
    Node* root = session.scene().root();
    auto& guard = root->addChild<Node3D>("Guard");
    auto& agent = guard.addComponent<BehaviorAgent>();
    agent.tree = {tree};
    agent.tickRate = kMaxBehaviorTickRate;
    session.play();
    REQUIRE(session.playing());
    Node* played = session.scene().find(guard.id());
    REQUIRE(played);
    auto* running = played->getComponent<BehaviorAgent>();
    REQUIRE(running);
    for (int i = 0; i < 5; ++i) {
        session.update(kFrame, input);
    }
    const auto path = runningBehaviorPath(*running);
    REQUIRE(path);
    // Первое ожидание первой последовательности.
    CHECK(*path == BehaviorPath{0, 0});
    const auto states = behaviorNodeStates(*running);
    REQUIRE(states.size() == 5);
    for (const BehaviorNodeState& state : states) {
        const bool onPath = state.path.size() <= path->size()
                            && std::equal(state.path.begin(), state.path.end(), path->begin());
        CHECK(state.running == onPath);
    }
    const BehaviorNode* leaf = running->runningNode();
    REQUIRE(leaf);
    CHECK(leaf == running->root()->children()[0]->children()[0].get());
    session.stop();
}

TEST_CASE_FIXTURE(Fixture, "Behaviour editing: Files create a behaviour tree that builds")
{
    ProjectFiles files(*session.project());
    const auto created = files.createBehaviorTree({}, "Patrol", newBehaviorTree(registry));
    REQUIRE(created);
    CHECK(created->extension() == kBehaviorTreeFileExtension);
    std::string error;
    const auto read = behaviorTreeFromJson(*readJsonFile(directory / *created), error);
    REQUIRE(read);
    CHECK(buildBehaviorTree(registry, *read, error));
}
