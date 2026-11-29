#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/camera/CameraDirector.hpp>
#include <yqlora/camera/FollowCamera.hpp>
#include <yqlora/camera/StaticCamera.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <cmath>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr float kNear = 1e-3f;

// Двигает свой узел вдоль X на speed м/с в onUpdate: так игра двигает
// персонажа, за которым следит камера.
struct Mover final : Component {
    YQLORA_TYPE(Mover, Component)

    void onUpdate(float deltaSeconds) override
    {
        auto& node = static_cast<Node3D&>(*owner());
        node.transform().setPosition(node.transform().position() + Vec3(speed * deltaSeconds, 0.0f, 0.0f));
    }

    float speed = 1.0f;
};

struct RegistryWithMover : test::EngineRegistry {
    RegistryWithMover()
    {
        registerComponent<Mover>();
    }
};

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        camera = &scene.root()->addChild<Camera3D>("Camera");
    }

    Node3D& node(const std::string& name, const Vec3& position)
    {
        auto& added = scene.root()->addChild<Node3D>(name);
        added.transform().setPosition(position);

        return added;
    }

    // Неподвижная камера на своём узле, смотрит туда, куда узел.
    StaticCamera& shot(const std::string& name, const Vec3& position, int priority)
    {
        auto& rig = node(name, position).addComponent<StaticCamera>();
        rig.setPriority(priority);

        return rig;
    }

    CameraDirector& director(CameraBlendCurve curve, float seconds)
    {
        auto& added = camera->addComponent<CameraDirector>();
        added.setDefaultBlend({curve, seconds});

        return added;
    }

    void run(float seconds, float frame = kFrame)
    {
        const int frames = static_cast<int>(std::lround(seconds / frame));
        for (int i = 0; i < frames; ++i) {
            scene.advance(frame);
        }
    }

    RegistryWithMover registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Camera3D* camera = nullptr;
};

NodeRef refTo(const Node& node)
{
    return {node.id()};
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Cameras: a rig on the camera's node moves the camera and points it at the target")
{
    const Node3D& player = node("Player", {1.0f, 0.0f, 0.0f});
    auto& rig = camera->addComponent<FollowCamera>();
    rig.setTarget(refTo(player));
    rig.setFov(40.0f);
    run(kFrame);

    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(1.0f, 2.0f, 5.0f)));
    const Vec3 toPlayer = glm::normalize(player.worldPosition() - camera->worldPosition());
    CHECK(math::nearlyEqual(camera->worldForward(), toPlayer));
    CHECK(camera->fovDegrees() == doctest::Approx(40.0f));
}

TEST_CASE("Cameras: FollowCamera covers half the way in its smoothing time at any frame rate")
{
    const auto halfWay = [](float frame) {
        Fixture fixture;
        Node3D& target = fixture.node("Target", Vec3(0.0f));
        auto& rig = fixture.camera->addComponent<FollowCamera>();
        rig.setTarget(refTo(target));
        rig.setOffsetSpace(FollowSpace::World);
        rig.setOffset({0.0f, 0.0f, 5.0f});
        rig.setLookAtTarget(false);
        rig.setPositionSmoothing(0.5f);
        // Первый кадр - сразу на месте, без сглаживания.
        fixture.run(frame, frame);
        CHECK(fixture.camera->worldPosition().x == doctest::Approx(0.0f));

        target.transform().setPosition({10.0f, 0.0f, 0.0f});
        fixture.run(0.5f, frame);

        return fixture.camera->worldPosition().x;
    };
    CHECK(halfWay(1.0f / 30.0f) == doctest::Approx(5.0f).epsilon(kNear));
    CHECK(halfWay(1.0f / 120.0f) == doctest::Approx(5.0f).epsilon(kNear));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Cameras: the director takes the rig with the higher priority, disabling it returns the other"
)
{
    CameraDirector& cameras = director(CameraBlendCurve::Cut, 0.0f);
    const StaticCamera& wide = shot("Wide", {0.0f, 0.0f, 10.0f}, 1);
    StaticCamera& close = shot("Close", {10.0f, 0.0f, 0.0f}, 2);
    int changes = 0;
    const Connection counter = cameras.onRigChanged.connect(
        cameras,
        [&](const ComponentRef<>& /*previous*/, const ComponentRef<>& /*current*/) {
            ++changes;
        }
    );
    run(kFrame);
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(10.0f, 0.0f, 0.0f)));
    CHECK(cameras.activeRig().component == close.id());

    close.setEnabled(false);
    run(kFrame);
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f, 0.0f, 10.0f)));
    CHECK(cameras.activeRig().component == wide.id());
    CHECK(changes == 2);
}

TEST_CASE_FIXTURE(Fixture, "Cameras: a blend lasts its time and lands on a rig that keeps moving")
{
    CameraDirector& cameras = director(CameraBlendCurve::Cut, 0.0f);
    shot("Start", Vec3(0.0f), 1);
    Node3D& runner = node("Runner", Vec3(0.0f));
    runner.addComponent<Mover>().speed = 2.0f;
    auto& chase = node("Chase", Vec3(0.0f)).addComponent<FollowCamera>();
    chase.setTarget(refTo(runner));
    chase.setOffsetSpace(FollowSpace::World);
    chase.setOffset({0.0f, 0.0f, 5.0f});
    chase.setLookAtTarget(false);
    chase.setBlend(RigBlend::Custom);
    chase.setBlendIn({CameraBlendCurve::Linear, 1.0f});
    run(kFrame);
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f)));

    chase.setPriority(2);
    run(0.5f);
    CHECK(cameras.isBlending());
    // Половина пути до рига, который сам ушёл вперёд.
    const Vec3 halfway = chase.pose().pose.position * 0.5f;
    CHECK(math::nearlyEqual(camera->worldPosition(), halfway, 0.1f));

    run(0.45f);
    CHECK(cameras.isBlending());
    run(0.1f);
    CHECK_FALSE(cameras.isBlending());
    CHECK(math::nearlyEqual(camera->worldPosition(), chase.pose().pose.position));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: a change in the middle of a blend starts from the in-between pose")
{
    director(CameraBlendCurve::Linear, 1.0f);
    shot("A", Vec3(0.0f), 1);
    StaticCamera& b = shot("B", {10.0f, 0.0f, 0.0f}, 0);
    StaticCamera& c = shot("C", {20.0f, 0.0f, 0.0f}, 0);
    run(kFrame);
    CHECK(camera->worldPosition().x == doctest::Approx(0.0f));

    b.setPriority(2);
    run(0.5f);
    const float between = camera->worldPosition().x;
    CHECK(between == doctest::Approx(5.0f).epsilon(0.05f));

    c.setPriority(3);
    run(kFrame);
    // Не скачок к A, B или C: переход к C идёт с того места, где камера была.
    CHECK(camera->worldPosition().x == doctest::Approx(between).epsilon(kNear));
    run(1.0f);
    CHECK(camera->worldPosition().x == doctest::Approx(20.0f));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: Cut places the camera at once")
{
    director(CameraBlendCurve::Linear, 1.0f);
    shot("A", Vec3(0.0f), 1);
    StaticCamera& b = shot("B", {10.0f, 0.0f, 0.0f}, 0);
    b.setBlend(RigBlend::Custom);
    b.setBlendIn({CameraBlendCurve::Cut, 1.0f});
    run(kFrame);

    b.setPriority(2);
    run(kFrame);
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(10.0f, 0.0f, 0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: the camera does not lag behind a character moved in onUpdate")
{
    Node3D& player = node("Player", Vec3(0.0f));
    player.addComponent<Mover>().speed = 3.0f;
    auto& rig = camera->addComponent<FollowCamera>();
    rig.setTarget(refTo(player));
    rig.setOffsetSpace(FollowSpace::World);
    rig.setOffset({0.0f, 1.0f, 4.0f});
    for (int frame = 0; frame < 10; ++frame) {
        run(kFrame);
        CHECK(math::nearlyEqual(camera->worldPosition(), player.worldPosition() + Vec3(0.0f, 1.0f, 4.0f)));
    }
}

TEST_CASE_FIXTURE(Fixture, "Cameras: a StaticCamera straight above its target looks down without breaking")
{
    const Node3D& target = node("Target", Vec3(0.0f));
    auto& rig = camera->addComponent<StaticCamera>();
    rig.setTarget(refTo(target));
    camera->transform().setPosition({0.0f, 10.0f, 0.0f});
    run(kFrame);

    CHECK(math::nearlyEqual(camera->worldForward(), Vec3(0.0f, -1.0f, 0.0f)));
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f, 10.0f, 0.0f)));
}
