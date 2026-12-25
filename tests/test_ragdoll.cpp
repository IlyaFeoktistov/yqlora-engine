#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/animation/Ragdoll.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <glm/gtx/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <map>
#include <optional>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
constexpr float kHipsHeight = 1.0f;

// Фигура из шести костей: таз, спина, голова, по бедру и голени на ногу.
struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        auto& floor = scene.root()->addChild<Node3D>("Floor");
        floor.transform().setPosition({0.0f, -0.5f, 0.0f});
        floor.addComponent<BoxCollider>().setSize({40.0f, 1.0f, 40.0f});
    }

    Node3D& bone(Node& parent, const std::string& name, const Vec3& position)
    {
        auto& node = parent.addChild<Node3D>(name);
        node.transform().setPosition(position);
        bones[name] = &node;

        return node;
    }

    Ragdoll& figure(Node& parent, const Vec3& position)
    {
        auto& node = parent.addChild<Node3D>("Figure");
        node.transform().setPosition(position);
        Node3D& hips = bone(node, "Hips", {0.0f, kHipsHeight, 0.0f});
        Node3D& spine = bone(hips, "Spine", {0.0f, 0.1f, 0.0f});
        bone(spine, "Head", {0.0f, 0.35f, 0.0f});
        for (const auto& [side, x] : {std::pair{"L", -0.12f}, std::pair{"R", 0.12f}}) {
            Node3D& thigh = bone(hips, std::string("Thigh.") + side, {x, -0.05f, 0.0f});
            bone(thigh, std::string("Shin.") + side, {0.0f, -0.42f, 0.0f});
        }
        const auto part = [&](const std::string& name, RagdollShape shape, Vec3 center, Vec3 size, float mass) {
            return RagdollPart{
                .bone = NodeRef{bones.at(name)->id()},
                .shape = shape,
                .center = center,
                .size = size,
                .mass = mass,
                .swing = 40.0f,
                .twist = 15.0f,
            };
        };
        auto& ragdoll = node.addComponent<Ragdoll>();
        ragdoll.setParts({
            part("Hips", RagdollShape::Box, Vec3(0.0f), {0.3f, 0.16f, 0.2f}, 12.0f),
            part("Spine", RagdollShape::Capsule, {0.0f, 0.16f, 0.0f}, {0.24f, 0.3f, 0.24f}, 20.0f),
            part("Head", RagdollShape::Sphere, {0.0f, 0.1f, 0.0f}, {0.2f, 0.2f, 0.2f}, 5.0f),
            part("Thigh.L", RagdollShape::Capsule, {0.0f, -0.21f, 0.0f}, {0.12f, 0.4f, 0.12f}, 8.0f),
            part("Shin.L", RagdollShape::Capsule, {0.0f, -0.2f, 0.0f}, {0.1f, 0.38f, 0.1f}, 4.0f),
            part("Thigh.R", RagdollShape::Capsule, {0.0f, -0.21f, 0.0f}, {0.12f, 0.4f, 0.12f}, 8.0f),
            part("Shin.R", RagdollShape::Capsule, {0.0f, -0.2f, 0.0f}, {0.1f, 0.38f, 0.1f}, 4.0f),
        });

        return ragdoll;
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            scene.advance(kFrame);
        }
    }

    Vec3 world(const std::string& name)
    {
        return bones.at(name)->worldPosition();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    std::map<std::string, Node3D*> bones;
};

// Угол между осями Y двух поворотов, градусы.
float swingBetween(const Quat& a, const Quat& b)
{
    const float cosine = glm::dot(a * Vec3(0.0f, 1.0f, 0.0f), b * Vec3(0.0f, 1.0f, 0.0f));

    return glm::degrees(std::acos(std::clamp(cosine, -1.0f, 1.0f)));
}

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "Ragdoll: limp, the body per bone falls and comes to rest on the floor within its joint limits"
)
{
    Ragdoll& ragdoll = figure(*scene.root(), Vec3(0.0f));
    ragdoll.setMode(RagdollMode::Limp);
    // Толчок вбок, чтобы фигура не стояла столбом, а сложилась.
    run(0.1f);
    ragdoll.addImpulse(ragdoll.partOf(NodeRef{bones.at("Spine")->id()}), {30.0f, 0.0f, 10.0f}, world("Head"));
    run(4.0f);
    for (int i = 0; i < static_cast<int>(ragdoll.parts().size()); ++i) {
        CHECK(glm::length(ragdoll.partVelocity(i)) < 0.05f);
        CHECK(ragdoll.partPosition(i).y > 0.0f);
        CHECK(ragdoll.partPosition(i).y < 0.5f);
    }
    // Кости - за телами: таз внизу. Колени и шея в пределах скреплений.
    CHECK(world("Hips").y < 0.4f);
    for (const char* side : {"L", "R"}) {
        const Quat thigh = glm::quat_cast(bones.at(std::string("Thigh.") + side)->worldMatrix());
        const Quat shin = glm::quat_cast(bones.at(std::string("Shin.") + side)->worldMatrix());
        CHECK(swingBetween(thigh, shin) <= 40.0f + 3.0f);
    }
}

TEST_CASE_FIXTURE(Fixture, "Ragdoll: powered, the muscles keep the animated pose and bring a hit part back")
{
    Ragdoll& ragdoll = figure(*scene.root(), Vec3(0.0f));
    ragdoll.setMode(RagdollMode::Powered);
    const Vec3 restFoot = world("Shin.L") + Vec3(0.0f, -0.4f, 0.0f);
    const auto foot = [&] {
        return Vec3(bones.at("Shin.L")->worldMatrix() * Vec4(0.0f, -0.4f, 0.0f, 1.0f));
    };
    run(2.0f);
    // Таз по анимации, ноги висят на мышцах против тяжести.
    CHECK(world("Hips").y == doctest::Approx(kHipsHeight).epsilon(0.001));
    CHECK(glm::length(foot() - restFoot) < 0.05f);

    const int shin = ragdoll.partOf(NodeRef{bones.at("Shin.L")->id()});
    ragdoll.addImpulse(shin, {0.0f, 0.0f, -15.0f}, ragdoll.partPosition(shin));
    run(0.1f);
    CHECK(glm::length(foot() - restFoot) > 0.1f);
    run(2.0f);
    CHECK(glm::length(foot() - restFoot) < 0.05f);
}

TEST_CASE_FIXTURE(
    Fixture,
    "Ragdoll: animated, the bodies follow the bones, a ray names the part, the owner's ray passes"
)
{
    Ragdoll& ragdoll = figure(*scene.root(), Vec3(0.0f));
    run(0.2f);
    // Анимация (здесь - код) поворачивает бедро: кость остаётся как есть,
    // тело голени идёт за ней.
    bones.at("Thigh.R")->transform().setRotationDegrees({-90.0f, 0.0f, 0.0f});
    run(0.2f);
    CHECK(bones.at("Thigh.R")->transform().rotationDegrees().x == doctest::Approx(-90.0f));
    const int shin = ragdoll.partOf(NodeRef{bones.at("Shin.R")->id()});
    const Vec3 shinCenter = Vec3(bones.at("Shin.R")->worldMatrix() * Vec4(0.0f, -0.2f, 0.0f, 1.0f));
    CHECK(glm::length(ragdoll.partPosition(shin) - shinCenter) < 0.02f);

    auto* physics = scene.system<PhysicsWorld>();
    const auto hit = physics->raycast(shinCenter + Vec3(0.0f, 1.0f, 0.0f), {0.0f, -1.0f, 0.0f}, 2.0f);
    REQUIRE(hit);
    CHECK(hit->node.id == ragdoll.owner()->id());
    CHECK(hit->link == shin);
    // Луч от узла выше рэгдолла не видит его тел.
    const auto own = physics->raycast(
        shinCenter + Vec3(0.0f, 1.0f, 0.0f),
        {0.0f, -1.0f, 0.0f},
        2.0f,
        QueryFilter{.ignore = NodeRef{scene.root()->id()}}
    );
    CHECK_FALSE(own);
}

TEST_CASE_FIXTURE(Fixture, "Ragdoll: a character walks with its own ragdoll and does not trip over it")
{
    auto& character = scene.root()->addChild<Node3D>("Character");
    character.transform().setPosition({0.0f, 0.05f, 0.0f});
    auto& controller = character.addComponent<CharacterController>();
    figure(character, Vec3(0.0f));
    run(0.3f);
    for (int i = 0; i < kFramesPerSecond; ++i) {
        controller.move({0.0f, 0.0f, -2.0f}, kFrame);
        scene.advance(kFrame);
    }
    // Прошёл весь путь и не поднялся на тела своих ног.
    CHECK(character.worldPosition().z == doctest::Approx(-2.0f).epsilon(0.01));
    CHECK(character.worldPosition().y == doctest::Approx(0.05f).epsilon(0.01));
}
