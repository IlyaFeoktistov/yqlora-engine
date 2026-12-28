#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/InverseKinematics.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <glm/geometric.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <string>
#include <vector>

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

TEST_CASE("ChainIK: a chain reaches a target within its length, keeps its links and respects its bend limit")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.setPlaying(true);
    auto& root = scene.createRoot<Node3D>("Root");
    std::vector<Node3D*> links{&root.addChild<Node3D>("Link 0")};
    for (int i = 1; i < 4; ++i) {
        auto& link = links.back()->addChild<Node3D>("Link " + std::to_string(i));
        link.transform().setPosition({1.0f, 0.0f, 0.0f});
        links.push_back(&link);
    }
    auto& target = root.addChild<Node3D>("Target");
    auto& chain = root.addComponent<ChainIK>();
    for (Node3D* link : links) {
        chain.bones.push_back({link->id()});
    }
    chain.target = {target.id()};
    target.transform().setPosition({1.5f, 1.5f, 0.3f});
    scene.advance(kFrame);
    checkNear(links.back()->worldPosition(), target.worldPosition(), 1.0e-2f);
    for (std::size_t i = 0; i + 1 < links.size(); ++i) {
        CHECK(glm::length(links[i + 1]->worldPosition() - links[i]->worldPosition()) == doctest::Approx(1.0f));
    }

    // Предел сгиба: между соседними звеньями не круче 20 градусов.
    chain.maxBend = 20.0f;
    target.transform().setPosition({0.5f, 2.0f, 0.0f});
    scene.advance(kFrame);
    for (std::size_t i = 1; i + 1 < links.size(); ++i) {
        const Vec3 before = glm::normalize(links[i]->worldPosition() - links[i - 1]->worldPosition());
        const Vec3 after = glm::normalize(links[i + 1]->worldPosition() - links[i]->worldPosition());
        CHECK(glm::degrees(std::acos(std::clamp(glm::dot(before, after), -1.0f, 1.0f))) <= 20.5f);
    }
}

namespace {

// Ноги персонажа над полом: таз на высоте 1, бедро - голень - стопа по
// 0.45 м, стопы на 0.1 м над подошвой (уровнем узла персонажа).
struct Legs {
    explicit Legs(float bodyHeight)
    {
        scene.setPlaying(true);
        world = &scene.createRoot<Node3D>("World");
        body = &world->addChild<Node3D>("Body");
        body->transform().setPosition({0.0f, bodyHeight, 0.0f});
        hips = &body->addChild<Node3D>("Hips");
        hips->transform().setPosition({0.0f, 1.0f, 0.0f});
        for (const float side : {-0.15f, 0.15f}) {
            auto& thigh = hips->addChild<Node3D>(side < 0.0f ? "Thigh.L" : "Thigh.R");
            thigh.transform().setPosition({side, 0.0f, 0.0f});
            auto& shin = thigh.addChild<Node3D>("Shin");
            // Колени чуть вперёд: сгиб знает, куда идти.
            shin.transform().setPosition({0.0f, -0.45f, -0.03f});
            auto& foot = shin.addChild<Node3D>("Foot");
            foot.transform().setPosition({0.0f, -0.45f, 0.03f});
            (side < 0.0f ? left : right) = &foot;
        }
        feet = &body->addComponent<FootIK>();
        feet->leftFoot = {left->id()};
        feet->rightFoot = {right->id()};
        feet->hips = {hips->id()};
    }

    Node3D& box(const std::string& name, const Vec3& center, const Vec3& size, const Vec3& degrees = Vec3(0.0f))
    {
        auto& node = world->addChild<Node3D>(name);
        node.transform().setPosition(center);
        node.transform().setRotationDegrees(degrees);
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame); ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* world = nullptr;
    Node3D* body = nullptr;
    Node3D* hips = nullptr;
    Node3D* left = nullptr;
    Node3D* right = nullptr;
    FootIK* feet = nullptr;
};

} // namespace

TEST_CASE("FootIK: on a step one foot stands higher and the hips go down by the difference, still between frames")
{
    // Персонаж стоит на ступеньке высотой 0.2: левая нога над ней, правая - над полом.
    Legs legs(0.2f);
    legs.box("Floor", {0.0f, -0.5f, 0.0f}, {10.0f, 1.0f, 10.0f});
    legs.box("Step", {-1.0f, 0.1f, 0.0f}, {2.0f, 0.2f, 2.0f});
    legs.run(1.5f);
    CHECK(legs.left->worldPosition().y == doctest::Approx(0.3f).epsilon(0.02));
    CHECK(legs.right->worldPosition().y == doctest::Approx(0.1f).epsilon(0.05));
    CHECK(legs.hips->worldPosition().y == doctest::Approx(1.0f).epsilon(0.01));

    const Vec3 left = legs.left->worldPosition();
    const Vec3 right = legs.right->worldPosition();
    legs.run(0.5f);
    checkNear(legs.left->worldPosition(), left, 1.0e-4f);
    checkNear(legs.right->worldPosition(), right, 1.0e-4f);
}

TEST_CASE("FootIK: on a lift going down the standing feet ride with the floor, at any frame rate")
{
    // Персонаж стоит на подъёмнике и едет с ним вниз на 2 м за 2 с: стоящие
    // стопы заперты на полу подъёмника, а не на высоте, где встали, - ноги
    // не поджимаются.
    for (const float frame : {1.0f / 20.0f, 1.0f / 60.0f, 1.0f / 240.0f}) {
        CAPTURE(frame);
        Legs legs(3.0f);
        Node3D& lift = legs.box("Lift", {0.0f, 2.5f, 0.0f}, {4.0f, 1.0f, 4.0f});
        legs.run(1.0f);
        CHECK(legs.left->worldPosition().y == doctest::Approx(3.1f).epsilon(0.01));
        constexpr float kSpeed = 1.0f;
        for (float time = 0.0f; time < 2.0f; time += frame) {
            lift.transform().setPosition(lift.transform().position() - Vec3(0.0f, kSpeed * frame, 0.0f));
            legs.body->transform().setPosition(legs.body->transform().position() - Vec3(0.0f, kSpeed * frame, 0.0f));
            legs.scene.advance(frame);
        }
        const float floor = lift.worldPosition().y + 0.5f;
        CHECK(legs.left->worldPosition().y == doctest::Approx(floor + 0.1f).epsilon(0.02));
        CHECK(legs.right->worldPosition().y == doctest::Approx(floor + 0.1f).epsilon(0.02));
        CHECK(legs.hips->worldPosition().y == doctest::Approx(floor + 1.0f).epsilon(0.01));
    }
}

TEST_CASE("FootIK: on a slope the foot turns to its normal, weight 0 leaves the pose")
{
    Legs legs(0.0f);
    legs.box("Floor", {0.0f, -0.5f, 0.0f}, {10.0f, 1.0f, 10.0f});
    // Склон 20 градусов под правой ногой, вершиной вровень с полом под ней.
    legs.box("Slope", {0.15f, -0.5f, 0.0f}, {0.2f, 1.0f, 1.0f}, {20.0f, 0.0f, 0.0f});
    legs.run(1.5f);
    const Vec3 normal = glm::rotate(Quat(glm::radians(Vec3(20.0f, 0.0f, 0.0f))), Vec3(0.0f, 1.0f, 0.0f));
    CHECK(glm::dot(legs.right->worldUp(), normal) > 0.99f);
    CHECK(glm::dot(legs.left->worldUp(), Vec3(0.0f, 1.0f, 0.0f)) > 0.99f);

    legs.feet->weight = 0.0f;
    legs.run(0.1f);
    checkNear(legs.right->worldPosition(), {0.15f, 0.1f, 0.0f}, 1.0e-3f);
    CHECK(glm::dot(legs.right->worldUp(), Vec3(0.0f, 1.0f, 0.0f)) > 0.999f);
}

TEST_CASE("ChainIK: a chain with a bend limit curls to a target that needs every joint bent")
{
    std::vector<Vec3> points;
    for (int i = 0; i < 7; ++i) {
        points.emplace_back(0.0f, 0.3f * static_cast<float>(i), 0.0f);
    }
    // Прямая цепочка 1.8 м, цель в 1.18 м: без сгиба во всех суставах не достать.
    const Vec3 target(0.6f, 1.0f, 0.2f);
    const std::vector<Vec3> solved = solveChain(points, target, 35.0f, kDefaultChainIterations);
    CHECK(glm::length(solved.back() - target) < 0.01f);
    for (std::size_t i = 1; i + 1 < solved.size(); ++i) {
        const Vec3 before = glm::normalize(solved[i] - solved[i - 1]);
        const Vec3 after = glm::normalize(solved[i + 1] - solved[i]);
        CHECK(glm::degrees(std::acos(std::clamp(glm::dot(before, after), -1.0f, 1.0f))) <= 35.5f);
    }
}
