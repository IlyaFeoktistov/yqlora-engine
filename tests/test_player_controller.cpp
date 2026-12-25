#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/AnimationPlayer.hpp>
#include <yqlora/animation/CharacterAnimator.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/gameplay/PlayerController.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/math/Pose.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

int framesOf(float seconds)
{
    return static_cast<int>(std::lround(seconds / kFrame));
}

// Пол с верхом на y = 0 от x = -50 до floorEnd, игрок на нём в начале
// координат, камера сцены позади и выше.
struct Fixture {
    explicit Fixture(float floorEnd = 50.0f)
    {
        settings.actions = defaultInputActions();
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        const float floorStart = -50.0f;
        box("Floor", {(floorStart + floorEnd) * 0.5f, -0.5f, 0.0f}, {floorEnd - floorStart, 1.0f, 100.0f});
        camera = &scene.root()->addChild<Camera3D>("Camera");
        camera->transform().setPosition({0.0f, 2.0f, 5.0f});
        player = &scene.root()->addChild<Node3D>("Player");
        controller = &player->addComponent<CharacterController>();
        walker = &player->addComponent<PlayerController>();
        walker->onJumped
            .connect(
                *walker,
                [this] {
                    ++jumps;
                }
            )
            .release();
        walker->onLanded
            .connect(
                *walker,
                [this](float speed) {
                    landedAt = speed;
                }
            )
            .release();
        // Встать на пол.
        idle(0.2f);
    }

    Node3D& box(const std::string& name, const Vec3& center, const Vec3& size)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(center);
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    void frame(const std::function<void(InputFeeder&)>& hold = {})
    {
        feeder.beginFrame();
        if (hold) {
            hold(feeder);
        }
        feeder.updateActions(settings);
        scene.advance(kFrame);
        top = std::max(top, player->worldPosition().y);
    }

    void idle(float seconds)
    {
        for (int i = 0; i < framesOf(seconds); ++i) {
            frame();
        }
    }

    void hold(Key key, float seconds)
    {
        for (int i = 0; i < framesOf(seconds); ++i) {
            frame([key](InputFeeder& keys) {
                keys.keyDown(key);
            });
        }
        frame([key](InputFeeder& keys) {
            keys.keyUp(key);
        });
    }

    // Нажать прыжок на один кадр и отпустить.
    void tapJump()
    {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::Space);
        });
        frame([](InputFeeder& keys) {
            keys.keyUp(Key::Space);
        });
    }

    float horizontalSpeed() const
    {
        return glm::length(Vec2(walker->velocity().x, walker->velocity().z));
    }

    test::EngineRegistry registry;
    InputSettings settings;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    Scene scene{services};
    Camera3D* camera = nullptr;
    Node3D* player = nullptr;
    CharacterController* controller = nullptr;
    PlayerController* walker = nullptr;
    int jumps = 0;
    float landedAt = -1.0f;
    float top = 0.0f;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "PlayerController: MoveY goes where the camera looks over the ground, even looking down")
{
    // Камера смотрит к +X и круто вниз.
    camera->transform().setRotation(lookRotationOf(90.0f, -70.0f));
    hold(Key::W, 1.0f);

    const Vec3 at = player->worldPosition();
    CHECK(at.x > 3.0f);
    CHECK(std::abs(at.z) < 0.01f);
    // По ходу он и повернулся.
    CHECK(math::nearlyEqual(player->worldForward(), Vec3(1.0f, 0.0f, 0.0f), 0.01f));
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: speeds up and slows down by its own rates")
{
    walker->setAcceleration(10.0f);
    walker->setDeceleration(20.0f);
    for (int i = 0; i < framesOf(0.2f); ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
        });
    }
    CHECK(horizontalSpeed() == doctest::Approx(2.0f));
    for (int i = 0; i < framesOf(0.5f); ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
        });
    }
    CHECK(horizontalSpeed() == doctest::Approx(kDefaultWalkSpeed));
    // Бег, отпустили: торможение 20 м/с за секунду.
    for (int i = 0; i < framesOf(0.5f); ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
            keys.keyDown(Key::LeftShift);
        });
    }
    CHECK(horizontalSpeed() == doctest::Approx(kDefaultSprintSpeed));
    frame([](InputFeeder& keys) {
        keys.keyUp(Key::W);
        keys.keyUp(Key::LeftShift);
    });
    idle(0.1f - kFrame);
    CHECK(horizontalSpeed() == doctest::Approx(kDefaultSprintSpeed - 2.0f).epsilon(0.01));
    idle(1.0f);
    CHECK(horizontalSpeed() == doctest::Approx(0.0f));
}

TEST_CASE("PlayerController: a jump rises jumpHeight under any gravity")
{
    for (const float scale : {1.0f, 0.4f}) {
        Fixture fixture;
        fixture.walker->setGravityScale(scale);
        const float ground = fixture.player->worldPosition().y;
        fixture.top = ground;
        fixture.walker->setJumpCut(1.0f);
        fixture.tapJump();
        fixture.idle(3.0f);
        CHECK(fixture.jumps == 1);
        CHECK(fixture.top - ground == doctest::Approx(kDefaultJumpHeight).epsilon(0.03));
    }
}

TEST_CASE("PlayerController: a jump just after the edge works, a later one does not")
{
    const auto jumpedAfterEdge = [](float late) {
        Fixture fixture(0.5f);
        fixture.walker->setMoveSpace(MoveSpace::World);
        // Идёт к +X, пока пол не кончится.
        int guard = framesOf(3.0f);
        while (fixture.controller->isGrounded() && guard-- > 0) {
            fixture.frame([](InputFeeder& keys) {
                keys.keyDown(Key::D);
            });
        }
        for (int i = 0; i < framesOf(late); ++i) {
            fixture.frame([](InputFeeder& keys) {
                keys.keyDown(Key::D);
            });
        }
        fixture.tapJump();

        return fixture.jumps;
    };

    CHECK(jumpedAfterEdge(kDefaultCoyoteTime * 0.5f) == 1);
    CHECK(jumpedAfterEdge(kDefaultCoyoteTime * 3.0f) == 0);
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: a press just before landing jumps on landing")
{
    walker->setJumpCut(1.0f);
    tapJump();
    // Падает: нажатие чуть до земли.
    int guard = framesOf(3.0f);
    while ((walker->velocity().y >= 0.0f || player->worldPosition().y > 0.1f) && guard-- > 0) {
        frame();
    }
    tapJump();
    idle(0.2f);
    CHECK(jumps == 2);
    CHECK(landedAt > 0.0f);
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: maxJumps 2 is a double jump, a third is not")
{
    walker->setMaxJumps(2);
    tapJump();
    idle(0.2f);
    tapJump();
    idle(0.2f);
    tapJump();
    CHECK(jumps == 2);
}

TEST_CASE("PlayerController: a short press makes a lower jump with jumpCut")
{
    const auto height = [](bool shortPress) {
        Fixture fixture;
        const float ground = fixture.player->worldPosition().y;
        fixture.top = ground;
        if (shortPress) {
            fixture.tapJump();
        } else {
            fixture.hold(Key::Space, 1.0f);
        }
        fixture.idle(2.0f);

        return fixture.top - ground;
    };

    CHECK(height(false) == doctest::Approx(kDefaultJumpHeight).epsilon(0.03));
    CHECK(height(true) < kDefaultJumpHeight * 0.5f);
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: under a low ceiling the player stays crouched")
{
    std::vector<bool> changes;
    walker->onCrouchChanged
        .connect(
            *walker,
            [&](bool crouching) {
                changes.push_back(crouching);
            }
        )
        .release();
    frame([](InputFeeder& keys) {
        keys.keyDown(Key::LeftCtrl);
    });
    CHECK(walker->isCrouching());
    CHECK(controller->height() == doctest::Approx(kDefaultCrouchHeight));

    // Потолок над головой сидящего, но ниже роста стоя.
    box("Ceiling", {0.0f, 1.4f, 0.0f}, {4.0f, 0.2f, 4.0f});
    frame([](InputFeeder& keys) {
        keys.keyUp(Key::LeftCtrl);
    });
    idle(0.2f);
    CHECK(walker->isCrouching());

    scene.root()->findChild("Ceiling")->setActive(false);
    idle(0.1f);
    CHECK_FALSE(walker->isCrouching());
    CHECK(changes == std::vector<bool>{true, false});
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: ToMovement turns at turnSpeed")
{
    walker->setMoveSpace(MoveSpace::World);
    walker->setTurnSpeed(90.0f);
    // Смотрит вдоль -Z, идёт к +X: поворот на 90 градусов за секунду.
    for (int i = 0; i < framesOf(0.5f); ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::D);
        });
    }
    CHECK(yawDegreesOf(player->worldForward()) == doctest::Approx(45.0f).epsilon(0.03));
    for (int i = 0; i < framesOf(1.0f); ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::D);
        });
    }
    CHECK(yawDegreesOf(player->worldForward()) == doctest::Approx(90.0f).epsilon(0.01));
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: with input off keys do nothing, setMoveInput and jump do")
{
    walker->setInputEnabled(false);
    walker->setMoveSpace(MoveSpace::World);
    hold(Key::D, 0.5f);
    CHECK(std::abs(player->worldPosition().x) < 0.01f);

    walker->setMoveInput(1.0f, 0.0f);
    idle(0.5f);
    CHECK(player->worldPosition().x > 1.0f);
    walker->jump();
    idle(0.1f);
    CHECK(jumps == 1);
}

TEST_CASE_FIXTURE(Fixture, "PlayerController: onLanded carries the fall speed")
{
    player->transform().setPosition({0.0f, 5.0f, 0.0f});
    idle(2.0f);
    // С 5 м: sqrt(2 * 9.81 * 5) м/с.
    CHECK(landedAt == doctest::Approx(std::sqrt(2.0f * 9.81f * 5.0f)).epsilon(0.03));
}

TEST_CASE_FIXTURE(
    Fixture,
    "CharacterAnimator: idle, walk, run, crouched walk and jump by the movement, steps matched to speed"
)
{
    auto& model = player->addChild<Node3D>("Model");
    auto& animations = model.addComponent<AnimationPlayer>();
    const auto clip = [&] {
        AnimationData data;
        data.loop = AnimationLoop::Loop;

        return addRuntimeAnimation(services, data);
    };
    auto& animator = player->addComponent<CharacterAnimator>();
    animator.idle = clip();
    animator.walk = clip();
    animator.run = clip();
    animator.crouch = clip();
    animator.crouchWalk = clip();
    animator.jump = clip();
    animator.walkSpeed = walker->walkSpeed();
    animator.runSpeed = walker->sprintSpeed();

    idle(0.2f);
    CHECK(animator.current() == animator.idle);
    CHECK(animations.current() == animator.idle);

    hold(Key::W, 1.0f);
    walker->setMoveInput(0.0f, 0.0f);
    frame([](InputFeeder& keys) {
        keys.keyDown(Key::W);
    });
    CHECK(animator.current() == animator.walk);
    CHECK(animations.speed == doctest::Approx(horizontalSpeed() / walker->walkSpeed()).epsilon(0.1));

    for (int i = 0; i < 20; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyDown(Key::W);
            keys.keyDown(Key::LeftShift);
        });
    }
    CHECK(animator.current() == animator.run);

    for (int i = 0; i < 20; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyUp(Key::LeftShift);
            keys.keyDown(Key::W);
            keys.keyDown(Key::LeftCtrl);
        });
    }
    CHECK(animator.current() == animator.crouchWalk);
    for (int i = 0; i < 30; ++i) {
        frame([](InputFeeder& keys) {
            keys.keyUp(Key::W);
            keys.keyDown(Key::LeftCtrl);
        });
    }
    CHECK(animator.current() == animator.crouch);
    frame([](InputFeeder& keys) {
        keys.keyUp(Key::LeftCtrl);
    });
    idle(0.5f);
    CHECK(animator.current() == animator.idle);

    tapJump();
    idle(0.1f);
    CHECK(animator.current() == animator.jump);
    idle(1.5f);
    CHECK(animator.current() == animator.idle);
}
