#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/debug/DebugLines.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/import/NavigationBake.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/navigation/NavigationAgent.hpp>
#include <yqlora/navigation/NavigationDebug.hpp>
#include <yqlora/navigation/NavigationLink3D.hpp>
#include <yqlora/navigation/NavigationMeshData.hpp>
#include <yqlora/navigation/NavigationObstacle.hpp>
#include <yqlora/navigation/NavigationRegion3D.hpp>
#include <yqlora/navigation/NavigationWorld.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Длина пути по его углам.
float lengthOf(const std::vector<Vec3>& path)
{
    float length = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i) {
        length += glm::length(path[i] - path[i - 1]);
    }

    return length;
}

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        region = &scene.root()->addChild<NavigationRegion3D>("Region");
    }

    // Неподвижный ящик size, стоящий низом на bottom, в области.
    Node3D& box(const std::string& name, const Vec3& size, const Vec3& bottom)
    {
        auto& node = region->addChild<Node3D>(name);
        node.transform().setPosition(bottom + Vec3(0.0f, size.y * 0.5f, 0.0f));
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    // Пол 20x20 м с верхом на y = 0.
    void floor()
    {
        box("Floor", {20.0f, 0.2f, 20.0f}, {0.0f, -0.2f, 0.0f});
    }

    // Печёт карту области и отдаёт её области ресурсом.
    NavigationMeshData bake()
    {
        scene.advance(kFrame);
        std::string error;
        auto data = bakeNavigation(scene, *region, error);
        INFO(error);
        REQUIRE(data);
        region->map = {services.resources().addRuntime(*data)};

        return *data;
    }

    // Агент на узле в position; с controller - через CharacterController.
    NavigationAgent& agent(const std::string& name, const Vec3& position, bool controller = false)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        if (controller) {
            node.addComponent<CharacterController>();
        }

        return node.addComponent<NavigationAgent>();
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame); ++i) {
            scene.advance(kFrame);
        }
    }

    NavigationWorld& navigation()
    {
        return *scene.system<NavigationWorld>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    NavigationRegion3D* region = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Navigation: on a plane with a box a path goes around the box")
{
    floor();
    box("Wall", {1.0f, 1.0f, 6.0f}, Vec3(0.0f));
    bake();

    const Vec3 from(-4.0f, 0.0f, 0.0f);
    const Vec3 to(4.0f, 0.0f, 0.0f);
    const std::vector<Vec3> path = navigation().findPath(from, to);
    REQUIRE(path.size() >= 3);
    CHECK(glm::length(path.front() - from) < 0.3f);
    CHECK(glm::length(path.back() - to) < 0.3f);
    // Прямо через стену - 8 м; вокруг её конца - заметно длиннее.
    CHECK(lengthOf(path) > 9.0f);
    // Ни один угол не внутри стены с отступом на радиус агента.
    for (const Vec3& corner : path) {
        const bool insideWall = std::abs(corner.x) < 0.5f + region->agentRadius - 0.05f
                                && std::abs(corner.z) < 3.0f + region->agentRadius - 0.05f;
        CHECK_FALSE(insideWall);
    }
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a point off the map gives the nearest point of the map")
{
    floor();
    bake();

    // Над полом на метр: ближайшая точка - на полу под ней (высота карты
    // точна до клетки по высоте).
    const auto above = navigation().nearestPoint({2.0f, 1.0f, 3.0f});
    REQUIRE(above);
    CHECK(std::abs(above->y) <= region->cellHeight + 0.01f);
    CHECK(above->x == doctest::Approx(2.0f).epsilon(0.05));
    // За краем пола: точка у края карты (край отступает на радиус агента).
    const auto beyond = navigation().nearestPoint({10.5f, 0.0f, 0.0f});
    REQUIRE(beyond);
    CHECK(beyond->x < 10.0f - region->agentRadius + 0.2f);
    CHECK(beyond->x > 9.0f);
    // Далеко от карты - ничего.
    CHECK_FALSE(navigation().nearestPoint({50.0f, 0.0f, 0.0f}));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a ray along the map stops at the box, a free one goes through")
{
    floor();
    box("Wall", {1.0f, 1.0f, 6.0f}, Vec3(0.0f));
    bake();

    const auto blocked = navigation().raycast({-4.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f});
    REQUIRE(blocked);
    CHECK(blocked->x == doctest::Approx(-0.5f - region->agentRadius).epsilon(0.1));
    CHECK_FALSE(navigation().raycast({-4.0f, 0.0f, 5.0f}, {4.0f, 0.0f, 5.0f}));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a step lower than the step height is walked, a higher one splits the map")
{
    floor();
    box("Low Step", {4.0f, 0.2f, 4.0f}, {-5.0f, 0.0f, 0.0f});
    box("High Ledge", {4.0f, 1.0f, 4.0f}, {5.0f, 0.0f, 0.0f});
    bake();

    // На ступеньку 0.2 м агент поднимается.
    CHECK_FALSE(navigation().findPath({-1.0f, 0.0f, 0.0f}, {-5.0f, 0.2f, 0.0f}).empty());
    // На уступ в метр - нет: он отдельная карта без пути с пола.
    CHECK(navigation().findPath({1.0f, 0.0f, 0.0f}, {5.0f, 1.0f, 0.0f}).empty());
}

TEST_CASE_FIXTURE(Fixture, "Navigation: without a baked map no path is found")
{
    floor();
    scene.advance(kFrame);
    CHECK(navigation().findPath({-4.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}).empty());
    CHECK_FALSE(navigation().nearestPoint(Vec3(0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: the map file goes through writing and loading unchanged")
{
    floor();
    const NavigationMeshData data = bake();
    REQUIRE_FALSE(data.layers.empty());

    const std::vector<std::uint8_t> bytes = navigationMeshFileBytes(data);
    std::string error;
    const auto loaded = navigationMeshFromBytes({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, error);
    REQUIRE(loaded);
    CHECK(*loaded == data);
    // Обрезанный файл - ошибка, а не порча памяти.
    CHECK_FALSE(navigationMeshFromBytes({reinterpret_cast<const char*>(bytes.data()), bytes.size() / 2}, error));
    CHECK_FALSE(navigationMeshFromBytes("not a map", error));
}

TEST_CASE_FIXTURE(Fixture, "Navigation agent: walks around the box to its target and fires onArrived")
{
    floor();
    box("Wall", {1.0f, 1.0f, 6.0f}, Vec3(0.0f));
    bake();
    NavigationAgent& walker = agent("Walker", {-4.0f, 0.0f, 0.0f});
    int arrived = 0;
    walker.onArrived
        .connect(
            walker,
            [&] {
                ++arrived;
            }
        )
        .release();
    run(0.1f);
    REQUIRE(walker.setDestination({4.0f, 0.0f, 0.0f}));
    CHECK(walker.isMoving());
    CHECK(walker.remainingDistance() > 9.0f);
    run(6.0f);

    auto& node = static_cast<Node3D&>(*walker.owner());
    CHECK(arrived == 1);
    CHECK_FALSE(walker.isMoving());
    CHECK(glm::length(Vec2(node.worldPosition().x - 4.0f, node.worldPosition().z)) <= walker.stoppingDistance + 0.05f);
    // Повёрнут по движению: последний отрезок пути шёл к +X.
    CHECK(node.worldForward().x > 0.5f);
}

TEST_CASE_FIXTURE(Fixture, "Navigation agent: an unreachable target fires onNoPath and nothing moves")
{
    floor();
    box("High Ledge", {4.0f, 1.0f, 4.0f}, {5.0f, 0.0f, 0.0f});
    bake();
    NavigationAgent& walker = agent("Walker", {-2.0f, 0.0f, 0.0f});
    int noPath = 0;
    walker.onNoPath
        .connect(
            walker,
            [&] {
                ++noPath;
            }
        )
        .release();
    run(0.1f);
    CHECK_FALSE(walker.setDestination({5.0f, 1.0f, 0.0f}));
    CHECK(noPath == 1);
    CHECK_FALSE(walker.isMoving());
    run(1.0f);
    CHECK(static_cast<Node3D&>(*walker.owner()).worldPosition().x == doctest::Approx(-2.0f).epsilon(0.02));
}

TEST_CASE_FIXTURE(Fixture, "Navigation agent: two agents facing each other in a corridor pass")
{
    floor();
    // Коридор шириной 3 м вдоль X.
    box("North Wall", {16.0f, 1.0f, 0.5f}, {0.0f, 0.0f, -1.75f});
    box("South Wall", {16.0f, 1.0f, 0.5f}, {0.0f, 0.0f, 1.75f});
    bake();
    NavigationAgent& east = agent("East", {-6.0f, 0.0f, 0.0f});
    NavigationAgent& west = agent("West", {6.0f, 0.0f, 0.0f});
    run(0.1f);
    REQUIRE(east.setDestination({6.0f, 0.0f, 0.0f}));
    REQUIRE(west.setDestination({-6.0f, 0.0f, 0.0f}));
    float closest = 100.0f;
    for (int i = 0; i < static_cast<int>(8.0f / kFrame); ++i) {
        scene.advance(kFrame);
        const Vec3 a = static_cast<Node3D&>(*east.owner()).worldPosition();
        const Vec3 b = static_cast<Node3D&>(*west.owner()).worldPosition();
        closest = std::min(closest, glm::length(Vec2(a.x - b.x, a.z - b.z)));
    }
    CHECK_FALSE(east.isMoving());
    CHECK_FALSE(west.isMoving());
    // Не прошли друг сквозь друга: держались не ближе двух радиусов (с допуском).
    CHECK(closest > east.radius + west.radius - 0.2f);
}

TEST_CASE_FIXTURE(Fixture, "Navigation agent: with a character controller it walks up a step by physics")
{
    floor();
    box("Step", {4.0f, 0.2f, 4.0f}, {4.0f, 0.0f, 0.0f});
    bake();
    NavigationAgent& walker = agent("Walker", {-2.0f, 0.1f, 0.0f}, true);
    run(0.5f);
    REQUIRE(walker.setDestination({4.0f, 0.2f, 0.0f}));
    run(4.0f);
    const Vec3 position = static_cast<Node3D&>(*walker.owner()).worldPosition();
    CHECK_FALSE(walker.isMoving());
    CHECK(position.y == doctest::Approx(0.2f).epsilon(0.05));
}

TEST_CASE_FIXTURE(Fixture, "Navigation agent: blocked by a wall the map does not know, it fires onStuck")
{
    floor();
    bake();
    // Стена после запекания: на карте её нет, а физика держит.
    auto& wall = scene.root()->addChild<Node3D>("Wall");
    wall.transform().setPosition({0.0f, 1.0f, 0.0f});
    wall.addComponent<BoxCollider>().setSize({1.0f, 2.0f, 20.0f});
    NavigationAgent& walker = agent("Walker", {-3.0f, 0.1f, 0.0f}, true);
    int stuck = 0;
    walker.onStuck
        .connect(
            walker,
            [&] {
                ++stuck;
            }
        )
        .release();
    run(0.5f);
    REQUIRE(walker.setDestination({3.0f, 0.0f, 0.0f}));
    run(5.0f);
    CHECK(stuck == 1);
    CHECK(walker.isMoving());
}

TEST_CASE_FIXTURE(Fixture, "Navigation gizmos: the map channel draws the baked map, the agents channel the agents")
{
    floor();
    const auto drawn = [&](std::string_view channel) {
        DebugLines lines;
        const DebugChannels channels{std::string(channel)};
        navigation().drawDebug(lines, {channels});

        return !lines.empty();
    };
    // Без карты и агентов рисовать нечего.
    CHECK_FALSE(drawn(kNavigationMapDebugChannel));
    CHECK_FALSE(drawn(kNavigationAgentsDebugChannel));

    bake();
    CHECK(drawn(kNavigationMapDebugChannel));
    NavigationAgent& walker = agent("Walker", {-4.0f, 0.0f, 0.0f});
    run(0.1f);
    REQUIRE(walker.setDestination({4.0f, 0.0f, 0.0f}));
    CHECK(drawn(kNavigationAgentsDebugChannel));
    // Чужой канал навигация не рисует.
    CHECK_FALSE(drawn("physics.colliders"));
}

namespace {

// Уступ в метр справа и связь с пола на него.
NavigationLink3D& ledgeWithLink(Fixture& fixture, NavigationLinkKind kind)
{
    fixture.floor();
    fixture.box("Ledge", {4.0f, 1.0f, 4.0f}, {5.0f, 0.0f, 0.0f});
    auto& link = fixture.region->addChild<NavigationLink3D>("Link");
    link.transform().setPosition({2.2f, 0.0f, 0.0f});
    // Конец - на уступе, в метре за его краем.
    link.end = {1.6f, 1.0f, 0.0f};
    link.kind = kind;

    return link;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Navigation links: a link joins the floor and a ledge, an agent jumps it and arrives")
{
    ledgeWithLink(*this, NavigationLinkKind::Jump);
    bake();

    const std::vector<Vec3> path = navigation().findPath({-2.0f, 0.0f, 0.0f}, {5.0f, 1.0f, 0.0f});
    REQUIRE_FALSE(path.empty());
    CHECK(path.back().y == doctest::Approx(1.0f).epsilon(0.15));

    NavigationAgent& walker = agent("Walker", {-2.0f, 0.0f, 0.0f});
    int arrived = 0;
    walker.onArrived
        .connect(
            walker,
            [&] {
                ++arrived;
            }
        )
        .release();
    run(0.1f);
    REQUIRE(walker.setDestination({5.0f, 1.0f, 0.0f}));
    float highest = 0.0f;
    for (int i = 0; i < static_cast<int>(6.0f / kFrame) && arrived == 0; ++i) {
        scene.advance(kFrame);
        highest = std::max(highest, static_cast<Node3D&>(*walker.owner()).worldPosition().y);
    }
    CHECK(arrived == 1);
    CHECK(static_cast<Node3D&>(*walker.owner()).worldPosition().y == doctest::Approx(1.0f).epsilon(0.15));
    // Прыжок - дуга: выше уступа по дороге.
    CHECK(highest > 1.1f);
}

TEST_CASE_FIXTURE(Fixture, "Navigation links: without the link the ledge is unreachable, a climb link is walked up")
{
    NavigationLink3D& link = ledgeWithLink(*this, NavigationLinkKind::Climb);
    link.setActive(false);
    bake();
    CHECK(navigation().findPath({-2.0f, 0.0f, 0.0f}, {5.0f, 1.0f, 0.0f}).empty());

    link.setActive(true);
    bake();
    NavigationAgent& climber = agent("Climber", {-2.0f, 0.1f, 0.0f}, true);
    run(0.5f);
    REQUIRE(climber.setDestination({5.0f, 1.0f, 0.0f}));
    run(6.0f);
    CHECK_FALSE(climber.isMoving());
    CHECK(static_cast<Node3D&>(*climber.owner()).worldPosition().y == doctest::Approx(1.0f).epsilon(0.1));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Navigation obstacles: a placed obstacle turns the path aside, a removed one gives the way back"
)
{
    floor();
    // Стена с проходом в 2 м посередине.
    box("North Wall", {1.0f, 1.0f, 6.0f}, {0.0f, 0.0f, -4.0f});
    box("South Wall", {1.0f, 1.0f, 6.0f}, {0.0f, 0.0f, 4.0f});
    bake();
    const Vec3 from(-4.0f, 0.0f, 0.0f);
    const Vec3 to(4.0f, 0.0f, 0.0f);
    const float straight = lengthOf(navigation().findPath(from, to));
    REQUIRE(straight > 0.0f);
    CHECK(straight < 8.5f);

    // Ящик в проходе: путь идёт в обход стены, не через проход.
    auto& crate = scene.root()->addChild<Node3D>("Crate");
    crate.transform().setPosition({0.0f, 0.5f, 0.0f});
    auto& obstacle = crate.addComponent<NavigationObstacle>();
    obstacle.size = {1.0f, 1.0f, 2.0f};
    run(0.2f);
    const std::vector<Vec3> blocked = navigation().findPath(from, to);
    REQUIRE_FALSE(blocked.empty());
    CHECK(lengthOf(blocked) > straight + 4.0f);

    // Ящик убран: снова через проход.
    crate.removeComponent(obstacle);
    run(0.2f);
    CHECK(lengthOf(navigation().findPath(from, to)) == doctest::Approx(straight).epsilon(0.05));
}

namespace {

constexpr Vec2 kScreen{800.0f, 600.0f};

// Игрок, ходящий по щелчку, и камера над точкой above, смотрящая вниз.
PlayerController& clickWalker(Fixture& fixture, const Vec3& above)
{
    auto& camera = fixture.scene.root()->addChild<Camera3D>("Camera");
    camera.transform().setPosition(above);
    camera.transform().setRotation(Quat(glm::radians(Vec3(-90.0f, 0.0f, 0.0f))));
    fixture.scene.system<UiSystem>()->setScreenSize(kScreen);
    NavigationAgent& agent = fixture.agent("Player", {-4.0f, 0.1f, 0.0f}, true);
    auto& player = agent.owner()->addComponent<PlayerController>();
    player.setInputEnabled(false);
    player.setClickToMove(true);
    player.setCamera(NodeRef{camera.id()});

    return player;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Click to move: a click leads the player to the point under the pointer")
{
    floor();
    bake();
    PlayerController& player = clickWalker(*this, {3.0f, 10.0f, 1.0f});
    auto& marker = scene.root()->addChild<Node3D>("Marker");
    player.setClickMarker(NodeRef{marker.id()});
    run(0.5f);

    // Середина экрана - точка пола под камерой.
    REQUIRE(player.moveToScreenPoint(kScreen * 0.5f));
    run(0.1f);
    CHECK(marker.active());
    CHECK(glm::length(marker.worldPosition() - Vec3(3.0f, 0.0f, 1.0f)) < 0.2f);
    run(5.0f);
    const Vec3 position = static_cast<Node3D&>(*player.owner()).worldPosition();
    CHECK(glm::length(Vec2(position.x - 3.0f, position.z - 1.0f)) < 0.3f);
    // Дошёл - метки нет.
    CHECK_FALSE(marker.active());
}

TEST_CASE_FIXTURE(Fixture, "Click to move: a point off the map leads to the nearest point of the map")
{
    floor();
    bake();
    PlayerController& player = clickWalker(*this, {0.0f, 10.0f, 0.0f});
    run(0.5f);
    // За краем пола: карта кончается раньше (отступ на радиус агента).
    REQUIRE(player.moveTo({10.5f, 0.0f, 0.0f}));
    auto* agent = player.owner()->getComponent<NavigationAgent>();
    CHECK(agent->destination().x < 10.0f);
    CHECK(agent->destination().x > 9.0f);
    // Далеко от карты - никуда.
    CHECK_FALSE(player.moveTo({40.0f, 0.0f, 0.0f}));
}

TEST_CASE_FIXTURE(Fixture, "Click to move: a movement key interrupts the click path")
{
    floor();
    bake();
    PlayerController& player = clickWalker(*this, {0.0f, 10.0f, 0.0f});
    run(0.5f);
    REQUIRE(player.moveTo({4.0f, 0.0f, 0.0f}));
    run(0.3f);
    auto* agent = player.owner()->getComponent<NavigationAgent>();
    CHECK(agent->isMoving());
    // Клавиша вбок: путь по щелчку забыт, ведут клавиши.
    player.setMoveInput(0.0f, 1.0f);
    run(0.1f);
    CHECK_FALSE(agent->isMoving());
}
