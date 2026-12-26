#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/camera/CameraDirector.hpp>
#include <yqlora/camera/FirstPersonCamera.hpp>
#include <yqlora/camera/FlyCamera.hpp>
#include <yqlora/camera/FollowCamera.hpp>
#include <yqlora/camera/StaticCamera.hpp>
#include <yqlora/camera/ThirdPersonCamera.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/CameraPreview.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <cmath>
#include <functional>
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
        settings.actions = defaultInputActions();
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

    void run(float seconds, float step = kFrame)
    {
        const int frames = static_cast<int>(std::lround(seconds / step));
        for (int i = 0; i < frames; ++i) {
            frame({}, step);
        }
    }

    // Кадр с вводом: hold держит клавиши и стики, сдвиг мыши - только этот кадр.
    void frame(const std::function<void(InputFeeder&)>& hold = {}, float seconds = kFrame)
    {
        feeder.beginFrame();
        if (hold) {
            hold(feeder);
        }
        feeder.updateActions(settings);
        scene.advance(seconds);
    }

    void moveMouse(const Vec2& delta)
    {
        frame([&](InputFeeder& keys) {
            keys.mouseMoved(Vec2(0.0f), delta);
        });
    }

    RegistryWithMover registry;
    InputSettings settings;
    Input input;
    InputFeeder feeder{input};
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

// Стандартные действия: мышь в обзоре - 0.1 на точку, чувствительность 1 -
// 0.1 градуса на точку; вверх по экрану - минус по Y окна.
constexpr float kPointsPerDegree = 10.0f;

TEST_CASE_FIXTURE(Fixture, "Cameras: LookX turns the yaw node, LookY tilts the rig and stops at its limit")
{
    Node3D& body = node("Body", Vec3(0.0f));
    auto& head = body.addChild<Node3D>("Head");
    head.transform().setPosition({0.0f, 1.6f, 0.0f});
    auto& rig = head.addComponent<FirstPersonCamera>();
    rig.setYawNode(refTo(body));
    rig.setMaxPitch(60.0f);

    moveMouse({90.0f * kPointsPerDegree, -30.0f * kPointsPerDegree});
    CHECK(rig.yaw() == doctest::Approx(90.0f));
    CHECK(rig.pitch() == doctest::Approx(30.0f));
    // Вправо - к +X; тело повернулось, но не наклонилось.
    CHECK(math::nearlyEqual(body.worldForward(), Vec3(1.0f, 0.0f, 0.0f)));
    CHECK(math::nearlyEqual(rig.forward(), Vec3(1.0f, 0.0f, 0.0f)));
    const float up = std::sin(glm::radians(30.0f));
    CHECK(math::nearlyEqual(head.worldForward(), Vec3(std::cos(glm::radians(30.0f)), up, 0.0f)));
    // Голова на своём месте над телом.
    CHECK(math::nearlyEqual(head.worldPosition(), Vec3(0.0f, 1.6f, 0.0f)));

    moveMouse({0.0f, -90.0f * kPointsPerDegree});
    CHECK(rig.pitch() == doctest::Approx(60.0f));
    moveMouse({0.0f, 200.0f * kPointsPerDegree});
    CHECK(rig.pitch() == doctest::Approx(-89.0f));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: the first person camera keeps a head offset that code moved and does not lag")
{
    Node3D& body = node("Body", Vec3(0.0f));
    auto& head = body.addChild<Node3D>("Head");
    head.transform().setPosition({0.0f, 1.6f, 0.0f});
    auto& rig = head.addComponent<FirstPersonCamera>();
    rig.setYawNode(refTo(body));
    rig.setPositionSmoothing(1.0f);
    frame();

    // Присед: код опускает голову, риг её не возвращает.
    head.transform().setPosition({0.0f, 1.0f, 0.0f});
    frame();
    CHECK(math::nearlyEqual(head.transform().position(), Vec3(0.0f, 1.0f, 0.0f)));
    // Тело ушло - камера с ним в том же кадре, несмотря на сглаживание.
    body.transform().setPosition({3.0f, 0.0f, 0.0f});
    moveMouse({90.0f * kPointsPerDegree, 0.0f});
    CHECK(math::nearlyEqual(head.worldPosition(), Vec3(3.0f, 1.0f, 0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: a first person camera without input follows the body turned by others")
{
    Node3D& body = node("Body", Vec3(0.0f));
    auto& head = body.addChild<Node3D>("Head");
    auto& rig = head.addComponent<FirstPersonCamera>();
    rig.setYawNode(refTo(body));
    rig.setInputEnabled(false);
    frame();

    // Тело поворачивает другой (контроллер по движению): камера не
    // возвращает его, а принимает его поворот.
    body.transform().setRotation(lookRotationOf(90.0f, 0.0f));
    run(0.5f);
    CHECK(math::nearlyEqual(body.worldForward(), Vec3(1.0f, 0.0f, 0.0f)));
    CHECK(rig.yaw() == doctest::Approx(90.0f));

    // Код повернул камеру - тело за ней.
    rig.setYawPitch(180.0f, 0.0f);
    frame();
    CHECK(math::nearlyEqual(body.worldForward(), Vec3(0.0f, 0.0f, 1.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: invertY tilts down when the mouse goes up")
{
    auto& rig = camera->addComponent<FirstPersonCamera>();
    rig.setInvertY(true);
    moveMouse({0.0f, -20.0f * kPointsPerDegree});

    CHECK(rig.pitch() == doctest::Approx(-20.0f));
    CHECK(camera->worldForward().y < 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "Cameras: a look rig starts from the rotation of its node")
{
    camera->transform().setRotation(glm::angleAxis(glm::radians(-90.0f), math::kWorldUp));
    auto& rig = camera->addComponent<FirstPersonCamera>();
    run(kFrame);

    CHECK(rig.yaw() == doctest::Approx(90.0f));
    CHECK(rig.pitch() == doctest::Approx(0.0f).epsilon(kNear));
    CHECK(math::nearlyEqual(camera->worldForward(), Vec3(1.0f, 0.0f, 0.0f)));
}

TEST_CASE("Cameras: the stick turns by lookSpeed per second at any frame rate")
{
    const auto turned = [](float frame) {
        Fixture fixture;
        auto& rig = fixture.camera->addComponent<FirstPersonCamera>();
        fixture.feeder.gamepadConnected(true);
        const int frames = static_cast<int>(std::lround(0.5f / frame));
        for (int i = 0; i < frames; ++i) {
            fixture.frame(
                [](InputFeeder& keys) {
                    keys.gamepadAxisMoved(GamepadAxis::RightStickX, 1.0f);
                },
                frame
            );
        }

        return rig.yaw();
    };

    CHECK(turned(1.0f / 30.0f) == doctest::Approx(kDefaultLookSpeed * 0.5f));
    CHECK(turned(1.0f / 144.0f) == doctest::Approx(kDefaultLookSpeed * 0.5f).epsilon(kNear));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: FlyCamera speeds up and slows down by its own rates")
{
    auto& rig = camera->addComponent<FlyCamera>();
    const auto forward = [](InputFeeder& keys) {
        keys.keyDown(Key::W);
    };
    // Разгон 20 м/с за секунду: 0.1 с - 2 м/с, четверть секунды - полные 5.
    for (int i = 0; i < 6; ++i) {
        frame(forward);
    }
    CHECK(glm::length(rig.velocity()) == doctest::Approx(2.0f));
    for (int i = 0; i < 30; ++i) {
        frame(forward);
    }
    CHECK(math::nearlyEqual(rig.velocity(), Vec3(0.0f, 0.0f, -kDefaultFlySpeed)));
    CHECK(camera->worldPosition().z < -1.0f);

    // С ускорением - в sprintMultiplier раз быстрее.
    for (int i = 0; i < 60; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
            keys.keyDown(Key::LeftShift);
        });
    }
    CHECK(glm::length(rig.velocity()) == doctest::Approx(kDefaultFlySpeed * kDefaultFlySprintMultiplier));

    // Отпустили: торможение 20 м/с за секунду, от 15 м/с - три четверти секунды.
    for (int i = 0; i < 30; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyUp(Key::W);
            keys.keyUp(Key::LeftShift);
        });
    }
    CHECK(glm::length(rig.velocity()) == doctest::Approx(5.0f));
    for (int i = 0; i < 15; ++i) {
        frame();
    }
    CHECK(glm::length(rig.velocity()) == doctest::Approx(0.0f));
    const Vec3 stopped = camera->worldPosition();
    frame();
    CHECK(math::nearlyEqual(camera->worldPosition(), stopped));

    // Вверх - по оси мира, куда бы ни смотрела камера.
    rig.setYawPitch(0.0f, -45.0f);
    for (int i = 0; i < 60; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::Space);
        });
    }
    CHECK(math::nearlyEqual(rig.velocity(), Vec3(0.0f, kDefaultFlySpeed, 0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Cameras: with input off the rig ignores input but follows addLook and teleport")
{
    auto& rig = camera->addComponent<FlyCamera>();
    rig.setInputEnabled(false);
    for (int i = 0; i < 30; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
            keys.mouseMoved(Vec2(0.0f), {100.0f, 0.0f});
        });
    }
    CHECK(rig.yaw() == doctest::Approx(0.0f));
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f)));

    rig.addLook(30.0f, 10.0f);
    rig.teleport({0.0f, 5.0f, 0.0f});
    frame();
    CHECK(rig.yaw() == doctest::Approx(30.0f));
    CHECK(rig.pitch() == doctest::Approx(10.0f));
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f, 5.0f, 0.0f)));
}

namespace {

// Игрок с коллайдером на 0,0,0 смотрит вдоль -Z; камера за ним на узле
// камеры: опора (0, 1.6, 0), дистанция 4 - камера в (0, 1.6, 4).
struct OrbitFixture : Fixture {
    OrbitFixture()
    {
        player->addComponent<BoxCollider>();
        rig = &camera->addComponent<ThirdPersonCamera>();
        rig->setTarget(refTo(*player));
        frame();
    }

    Node3D* player = &node("Player", Vec3(0.0f));
    ThirdPersonCamera* rig = nullptr;
};

constexpr float kWallFace = 2.4f;

} // namespace

TEST_CASE_FIXTURE(OrbitFixture, "Cameras: a wall pulls the third person camera in at once and lets it out smoothly")
{
    // Тело самой цели камера не видит, хотя опора внутри него.
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(0.0f, 1.6f, kDefaultOrbitDistance)));
    CHECK(math::nearlyEqual(camera->worldForward(), math::kWorldForward));

    Node3D& wall = node("Wall", {0.0f, 1.6f, kWallFace + 0.1f});
    wall.addComponent<BoxCollider>().setSize({4.0f, 4.0f, 0.2f});
    frame();
    const float atWall = kWallFace - kDefaultCollisionRadius;
    CHECK(rig->currentDistance() == doctest::Approx(atWall).epsilon(0.01));
    CHECK(camera->worldPosition().z == doctest::Approx(atWall).epsilon(0.01));
    CHECK(rig->distance() == doctest::Approx(kDefaultOrbitDistance));

    wall.transform().setPosition({100.0f, 0.0f, 0.0f});
    frame();
    CHECK(rig->currentDistance() > atWall);
    CHECK(rig->currentDistance() < kDefaultOrbitDistance - 1.0f);
    // За время возврата - половина пути, потом до конца.
    run(kDefaultCollisionRecovery - kFrame);
    const float halfWay = (atWall + kDefaultOrbitDistance) * 0.5f;
    CHECK(rig->currentDistance() == doctest::Approx(halfWay).epsilon(0.02));
    run(3.0f);
    CHECK(rig->currentDistance() == doctest::Approx(kDefaultOrbitDistance).epsilon(0.001));
}

TEST_CASE_FIXTURE(OrbitFixture, "Cameras: the orbit keeps distance and tilt within limits, the wheel zooms")
{
    frame([](InputFeeder& keys) {
        keys.wheelScrolled(2.0f);
    });
    CHECK(rig->distance() == doctest::Approx(kDefaultOrbitDistance - 2.0f * kDefaultZoomStep));
    rig->setDistance(100.0f);
    CHECK(rig->distance() == doctest::Approx(kDefaultMaxOrbitDistance));
    rig->setDistance(0.0f);
    CHECK(rig->distance() == doctest::Approx(kDefaultMinOrbitDistance));

    moveMouse({0.0f, 500.0f * kPointsPerDegree});
    CHECK(rig->pitch() == doctest::Approx(kDefaultOrbitMinPitch));
    // Сверху камера над опорой и смотрит на неё.
    CHECK(camera->worldPosition().y > 1.6f);
    moveMouse({0.0f, -500.0f * kPointsPerDegree});
    CHECK(rig->pitch() == doctest::Approx(kDefaultOrbitMaxPitch));
}

TEST_CASE_FIXTURE(OrbitFixture, "Cameras: the third person camera goes behind the target after recenterDelay")
{
    rig->setRecenterDelay(1.0f);
    // Цель повернулась к +X, а игрок смотрит вдоль -Z.
    player->transform().setRotation(glm::angleAxis(glm::radians(-90.0f), math::kWorldUp));
    run(0.9f);
    CHECK(rig->yaw() == doctest::Approx(0.0f));

    run(5.0f);
    CHECK(rig->yaw() == doctest::Approx(90.0f).epsilon(0.01));
    // Обзор мышью снова откладывает возврат.
    moveMouse({-45.0f * kPointsPerDegree, 0.0f});
    run(0.5f);
    CHECK(rig->yaw() == doctest::Approx(45.0f).epsilon(0.01));
}

TEST_CASE_FIXTURE(OrbitFixture, "Cameras: forward() is the view of the third person camera over the ground plan")
{
    rig->setYawPitch(30.0f, -40.0f);
    frame();
    Vec3 view = camera->worldForward();
    view.y = 0.0f;
    CHECK(math::nearlyEqual(rig->forward(), glm::normalize(view)));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Cameras: in the edited scene a rig's pose is worked out without input and without moving nodes"
)
{
    scene.setPlaying(false);
    Node3D& player = node("Player", Vec3(0.0f));
    player.addComponent<BoxCollider>();
    player.transform().setRotation(glm::angleAxis(glm::radians(-90.0f), math::kWorldUp));
    camera->transform().setPosition({5.0f, 5.0f, 5.0f});
    auto& orbit = camera->addComponent<ThirdPersonCamera>();
    orbit.setTarget(refTo(player));
    orbit.setFov(40.0f);
    // Ввод в редактируемой сцене риг не видит.
    feeder.mouseMoved(Vec2(0.0f), {500.0f, 300.0f});
    feeder.updateActions(settings);

    // За спиной цели, которая смотрит к +X: опора (0, 1.6, 0), дистанция 4.
    auto pose = orbit.restPose();
    REQUIRE(pose);
    CHECK(math::nearlyEqual(pose->pose.position, Vec3(-kDefaultOrbitDistance, 1.6f, 0.0f)));
    CHECK(math::nearlyEqual(pose->pose.rotation * math::kWorldForward, Vec3(1.0f, 0.0f, 0.0f)));
    CHECK(pose->fov == doctest::Approx(40.0f));
    CHECK(math::nearlyEqual(camera->worldPosition(), Vec3(5.0f)));

    // Стена в редактируемой сцене приближает и позу в покое.
    Node3D& wall = node("Wall", {-kWallFace - 0.1f, 1.6f, 0.0f});
    wall.addComponent<BoxCollider>().setSize({0.2f, 4.0f, 4.0f});
    pose = orbit.restPose();
    REQUIRE(pose);
    CHECK(pose->pose.position.x == doctest::Approx(-(kWallFace - kDefaultCollisionRadius)).epsilon(0.01));

    // Превью выбранной камеры с ригом - из позы рига, кадр - этой камеры.
    const auto preview = editor::cameraPreviewOf(camera);
    REQUIRE(preview);
    CHECK(preview->camera == camera);
    REQUIRE(preview->pose);
    CHECK(*preview->pose == *pose);

    // Риг не на камере: кадр главной камеры, поза рига.
    Node3D& shot = node("Shot", {0.0f, 3.0f, 3.0f});
    auto& follow = shot.addComponent<FollowCamera>();
    follow.setTarget(refTo(player));
    const auto shotPreview = editor::cameraPreviewOf(&shot);
    REQUIRE(shotPreview);
    CHECK(shotPreview->camera == camera);
    REQUIRE(shotPreview->pose);
    CHECK(*shotPreview->pose == *follow.restPose());
    CHECK(math::nearlyEqual(shot.worldPosition(), Vec3(0.0f, 3.0f, 3.0f)));

    // Риг с обзором стоит, как стоит его узел.
    Node3D& eyes = node("Eyes", {1.0f, 1.7f, 0.0f});
    auto& look = eyes.addComponent<FirstPersonCamera>();
    REQUIRE(look.restPose());
    CHECK(math::nearlyEqual(look.restPose()->pose.position, Vec3(1.0f, 1.7f, 0.0f)));
    // Без рига и не камера - превью нет.
    CHECK_FALSE(editor::cameraPreviewOf(&wall));
}

TEST_CASE_FIXTURE(OrbitFixture, "Cameras: a wheel step zooms in as smoothly as out, not at once like a wall")
{
    frame([](InputFeeder&) {
    });
    const float before = rig->currentDistance();
    frame([](InputFeeder& keys) {
        keys.wheelScrolled(1.0f);
    });
    const float after = rig->currentDistance();
    // Шаг колеса - kDefaultZoomStep; за кадр камера проходит только часть
    // его, но через полсекунды доходит.
    CHECK(after < before);
    CHECK(before - after < kDefaultZoomStep * 0.9f);
    for (int i = 0; i < 30; ++i) {
        frame([](InputFeeder&) {
        });
    }
    CHECK(rig->currentDistance() == doctest::Approx(before - kDefaultZoomStep).epsilon(0.02));
}
