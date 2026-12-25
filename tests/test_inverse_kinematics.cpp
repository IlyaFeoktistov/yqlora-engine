#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/InverseKinematics.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <glm/geometric.hpp>
#include <glm/gtx/quaternion.hpp>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Рука вниз от плеча на высоте 2: плечо - локоть 1 м, локоть - кисть 1 м.
struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        root = &scene.createRoot<Node3D>("Root");
        shoulder = &root->addChild<Node3D>("Shoulder");
        shoulder->transform().setPosition({0.0f, 2.0f, 0.0f});
        elbow = &shoulder->addChild<Node3D>("Elbow");
        elbow->transform().setPosition({0.0f, -1.0f, 0.0f});
        hand = &elbow->addChild<Node3D>("Hand");
        hand->transform().setPosition({0.0f, -1.0f, 0.0f});
        target = &root->addChild<Node3D>("Target");
        limb = &root->addComponent<TwoBoneIK>();
        limb->end = {hand->id()};
        limb->target = {target->id()};
    }

    void step(int frames = 1)
    {
        for (int i = 0; i < frames; ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* root = nullptr;
    Node3D* shoulder = nullptr;
    Node3D* elbow = nullptr;
    Node3D* hand = nullptr;
    Node3D* target = nullptr;
    TwoBoneIK* limb = nullptr;
};

void checkNear(const Vec3& a, const Vec3& b, float tolerance = 1.0e-3f)
{
    CAPTURE(a.x);
    CAPTURE(a.y);
    CAPTURE(a.z);
    CHECK(glm::length(a - b) < tolerance);
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "TwoBoneIK: a reachable target is reached exactly, the bones keep their lengths")
{
    target->transform().setPosition({1.0f, 1.0f, 0.5f});
    step();
    checkNear(hand->worldPosition(), target->worldPosition());
    CHECK(glm::length(elbow->worldPosition() - shoulder->worldPosition()) == doctest::Approx(1.0f));
    CHECK(glm::length(hand->worldPosition() - elbow->worldPosition()) == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "TwoBoneIK: an unreachable target stretches the limb straight toward it")
{
    target->transform().setPosition({0.0f, 2.0f, 5.0f});
    step();
    checkNear(elbow->worldPosition(), {0.0f, 2.0f, 1.0f});
    checkNear(hand->worldPosition(), {0.0f, 2.0f, 2.0f});
}

TEST_CASE_FIXTURE(Fixture, "TwoBoneIK: the knee bends toward the pole")
{
    auto& pole = root->addChild<Node3D>("Pole");
    limb->pole = {pole.id()};
    target->transform().setPosition({0.0f, 0.8f, 0.0f});
    pole.transform().setPosition({0.0f, 1.0f, 5.0f});
    step();
    CHECK(elbow->worldPosition().z > 0.5f);
    checkNear(hand->worldPosition(), target->worldPosition());
    pole.transform().setPosition({0.0f, 1.0f, -5.0f});
    step();
    CHECK(elbow->worldPosition().z < -0.5f);
}

TEST_CASE_FIXTURE(Fixture, "TwoBoneIK: weight 0 leaves the pose, a partial weight does not pile up over frames")
{
    target->transform().setPosition({1.0f, 1.0f, 0.0f});
    limb->weight = 0.0f;
    step();
    checkNear(hand->worldPosition(), {0.0f, 0.0f, 0.0f});
    limb->weight = 0.5f;
    step();
    const Vec3 once = hand->worldPosition();
    step(30);
    checkNear(hand->worldPosition(), once);
    CHECK(glm::length(once - target->worldPosition()) > 0.1f);
}

TEST_CASE_FIXTURE(Fixture, "LookAtIK: the head turns toward the target and stops at its limit, shared between bones")
{
    auto& neck = root->addChild<Node3D>("Neck");
    neck.transform().setPosition({0.0f, 1.5f, 0.0f});
    auto& head = neck.addChild<Node3D>("Head");
    head.transform().setPosition({0.0f, 0.2f, 0.0f});
    auto& look = root->addComponent<LookAtIK>();
    look.bones = {{neck.id()}, {head.id()}};
    look.target = {target->id()};
    look.maxAngle = 30.0f;
    // Цель справа под прямым углом: голова останавливается на 30 градусах.
    target->transform().setPosition({10.0f, 1.7f, 0.0f});
    step();
    const Vec3 forward = glm::rotate(
        head.transform().rotation() * neck.transform().rotation(),
        Vec3(0.0f, 0.0f, -1.0f)
    );
    CHECK(glm::degrees(std::acos(glm::dot(forward, Vec3(0.0f, 0.0f, -1.0f)))) == doctest::Approx(30.0f).epsilon(0.02));
    CHECK(glm::degrees(glm::angle(neck.transform().rotation())) == doctest::Approx(15.0f).epsilon(0.02));
    CHECK(forward.x > 0.0f);

    // Цель в пределах - взгляд точно на неё.
    look.maxAngle = 90.0f;
    target->transform().setPosition({1.0f, 1.7f, -3.0f});
    step();
    const Vec3 looking = glm::rotate(
        head.transform().rotation() * neck.transform().rotation(),
        Vec3(0.0f, 0.0f, -1.0f)
    );
    CHECK(glm::dot(looking, glm::normalize(Vec3(1.0f, 0.0f, -3.0f))) > 0.999f);
}

TEST_CASE_FIXTURE(Fixture, "AimIK: what the arm holds points at the target")
{
    auto& gun = hand->addChild<Node3D>("Gun");
    gun.transform().setPosition({0.0f, 0.0f, -0.3f});
    auto& aim = root->addComponent<AimIK>();
    aim.bones = {{shoulder->id()}, {elbow->id()}};
    aim.pointer = {gun.id()};
    aim.target = {target->id()};
    limb->weight = 0.0f;
    target->transform().setPosition({4.0f, 3.0f, -6.0f});
    step();
    const Vec3 forward = gun.worldForward();
    const Vec3 wanted = glm::normalize(target->worldPosition() - gun.worldPosition());
    CHECK(glm::dot(forward, wanted) > 0.995f);
}
