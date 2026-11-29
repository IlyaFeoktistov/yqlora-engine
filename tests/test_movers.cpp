#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/gameplay/Oscillator.hpp>
#include <yqlora/gameplay/PathMover.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/gameplay/Rotator.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/math/Pose.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
const Vec3 kFirst{2.0f, 0.0f, 0.0f};
const Vec3 kSecond{2.0f, 0.0f, 2.0f};

// Узел "Mover" в начале координат и путь из двух точек по секунде на
// отрезок, ровно; номера точек, до которых он доехал.
struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        mover = &node("Mover", Vec3(0.0f));
        path = &mover->addComponent<PathMover>();
        path->setPoints({ref(node("First", kFirst)), ref(node("Second", kSecond))});
        path->setTiming(PathTiming::Duration);
        path->setEasing(Easing::Linear);
        path->onArrived
            .connect(
                *path,
                [this](int index) {
                    arrivals.push_back(index);
                }
            )
            .release();
    }

    Node3D& node(const std::string& name, const Vec3& position, Node* parent = nullptr)
    {
        auto& added = (parent ? *parent : *scene.root()).addChild<Node3D>(name);
        added.transform().setPosition(position);

        return added;
    }

    static NodeRef ref(const Node& node)
    {
        return {node.id()};
    }

    void run(float seconds)
    {
        const int frames = static_cast<int>(std::lround(seconds / kFrame));
        for (int i = 0; i < frames; ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* mover = nullptr;
    PathMover* path = nullptr;
    std::vector<int> arrivals;
};

using Arrivals = std::vector<int>;

} // namespace

TEST_CASE_FIXTURE(Fixture, "Movers: Once, PingPong and Loop pass the points in their own order")
{
    path->setMode(PathMode::Once);
    run(3.0f);
    CHECK(arrivals == Arrivals{1, 2});
    CHECK_FALSE(path->isMoving());
    CHECK(math::nearlyEqual(mover->worldPosition(), kSecond));
}

TEST_CASE("Movers: PingPong turns at the ends, Loop goes from the last point to the first")
{
    Fixture pingPong;
    pingPong.run(4.1f);
    CHECK(pingPong.arrivals == Arrivals{1, 2, 1, 0});

    Fixture loop;
    loop.path->setMode(PathMode::Loop);
    loop.run(4.1f);
    CHECK(loop.arrivals == Arrivals{1, 2, 0, 1});
}

TEST_CASE_FIXTURE(Fixture, "Movers: the mover waits at each point")
{
    path->setWait(1.0f);
    // Доехал за секунду и стоит ещё секунду.
    run(1.5f);
    CHECK(arrivals == Arrivals{1});
    CHECK(math::nearlyEqual(mover->worldPosition(), kFirst));
    run(1.6f);
    CHECK(arrivals == Arrivals{1, 2});
}

TEST_CASE_FIXTURE(Fixture, "Movers: toggle midway turns back to the other end, goTo stops at its point")
{
    path->setAutostart(false);
    run(0.5f);
    CHECK(math::nearlyEqual(mover->worldPosition(), Vec3(0.0f)));

    path->toggle();
    run(0.5f);
    CHECK(mover->worldPosition().x > 0.5f);
    // Посреди первого отрезка - назад к началу.
    path->toggle();
    run(1.0f);
    CHECK(arrivals == Arrivals{0});
    CHECK_FALSE(path->isMoving());
    CHECK(math::nearlyEqual(mover->worldPosition(), Vec3(0.0f)));

    path->goTo(2);
    run(2.5f);
    CHECK(arrivals == Arrivals{0, 1, 2});
    CHECK_FALSE(path->isMoving());
    CHECK(math::nearlyEqual(mover->worldPosition(), kSecond));
}

TEST_CASE("Movers: the path is taken at game start, points riding along do not change it")
{
    Fixture fixture;
    // Точки - дети движущегося узла: едут с ним.
    fixture.path->setPoints({
        Fixture::ref(fixture.node("Near", kFirst, fixture.mover)),
        Fixture::ref(fixture.node("Far", kSecond, fixture.mover)),
    });
    fixture.path->setMode(PathMode::Once);
    fixture.run(3.0f);
    CHECK(fixture.arrivals == Arrivals{1, 2});
    CHECK(math::nearlyEqual(fixture.mover->worldPosition(), kSecond));
    const std::vector<Vec3> points = fixture.path->pathPoints();
    REQUIRE(points.size() == 3);
    CHECK(math::nearlyEqual(points[1], kFirst));
}

TEST_CASE("Movers: in the edited scene the path is where the node and the points stand now")
{
    Fixture fixture;
    fixture.scene.setPlaying(false);
    const std::vector<Vec3> points = fixture.path->pathPoints();
    REQUIRE(points.size() == 3);
    CHECK(math::nearlyEqual(points[0], Vec3(0.0f)));
    CHECK(math::nearlyEqual(points[2], kSecond));
}

TEST_CASE("Movers: a kinematic platform on a path carries a character standing on it")
{
    Fixture fixture;
    // Платформа 4x1x4 с верхом на y = 0 едет к +X на 2 м за секунду.
    Node3D& platform = fixture.node("Platform", {0.0f, -0.5f, 0.0f});
    platform.addComponent<BoxCollider>().setSize({4.0f, 1.0f, 4.0f});
    platform.addComponent<RigidBody>().setMotion(BodyMotion::Kinematic);
    auto& ride = platform.addComponent<PathMover>();
    ride.setPoints({Fixture::ref(fixture.node("Stop", {2.0f, -0.5f, 0.0f}))});
    ride.setMode(PathMode::Once);
    ride.setTiming(PathTiming::Duration);
    ride.setAutostart(false);

    Node3D& player = fixture.node("Player", {0.0f, 0.05f, 0.0f});
    player.addComponent<CharacterController>();
    player.addComponent<PlayerController>().setInputEnabled(false);
    fixture.run(0.3f);
    const float startX = player.worldPosition().x;

    ride.play();
    fixture.run(1.5f);
    CHECK(platform.worldPosition().x == doctest::Approx(2.0f));
    CHECK(player.worldPosition().x - startX == doctest::Approx(2.0f).epsilon(0.05));
}

TEST_CASE_FIXTURE(Fixture, "Movers: Oscillator is back at the start after a period, Rotator turns at its speed")
{
    path->setAutostart(false);
    Node3D& coin = node("Coin", {0.0f, 1.0f, 0.0f});
    auto& sway = coin.addComponent<Oscillator>();
    sway.setPositionAmplitude({0.0f, 0.5f, 0.0f});
    sway.setPeriod(1.0f);
    auto& spin = coin.addComponent<Rotator>();
    spin.setSpeed(90.0f);

    run(0.25f);
    CHECK(coin.worldPosition().y == doctest::Approx(1.5f).epsilon(0.01));
    run(0.75f);
    CHECK(coin.worldPosition().y == doctest::Approx(1.0f).epsilon(0.01));
    // Вокруг своей вертикали +90 градусов за секунду: взгляд к -X.
    CHECK(math::nearlyEqual(coin.worldForward(), Vec3(-1.0f, 0.0f, 0.0f), 0.01f));

    const auto [low, high] = sway.swingEnds();
    CHECK(math::nearlyEqual(low, Vec3(0.0f, 0.5f, 0.0f)));
    CHECK(math::nearlyEqual(high, Vec3(0.0f, 1.5f, 0.0f)));
}
