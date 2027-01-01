#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/Vehicle.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr float kGravity = 9.81f;
constexpr float kCarMass = 1500.0f;
constexpr float kWheelRadius = 0.35f;
// Колёса ниже узла машины и от середины по ширине и длине.
constexpr float kWheelDrop = 0.3f;
constexpr float kHalfTrack = 0.8f;
constexpr float kHalfBase = 1.3f;
constexpr float kBrakeTorque = 1500.0f;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    // Неподвижная плита, верх которой на высоте 0, наклонённая на slope
    // градусов вокруг X (подъём в сторону -Z).
    void ground(float slopeDegrees = 0.0f)
    {
        auto& node = scene.root()->addChild<Node3D>("Ground");
        node.transform().setRotation(glm::angleAxis(glm::radians(slopeDegrees), Vec3(1.0f, 0.0f, 0.0f)));
        node.transform().setPosition({0.0f, -0.5f, 0.0f});
        node.addComponent<BoxCollider>().setSize({400.0f, 1.0f, 400.0f});
    }

    // Машина с задним приводом: колёса стоят на высоте своего радиуса над
    // землёй, если машина на высоте height.
    Vehicle& car(float height = kWheelRadius + kWheelDrop, const Quat& rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f))
    {
        auto& node = scene.root()->addChild<Node3D>("Car");
        node.transform().setPosition({0.0f, height, 0.0f});
        node.transform().setRotation(rotation);
        auto& body = node.addComponent<RigidBody>();
        body.setMass(kCarMass);
        body.setInterpolation(false);
        node.addComponent<BoxCollider>().setSize({1.8f, 0.5f, 4.0f});
        auto& vehicle = node.addComponent<Vehicle>();
        for (const float side : {-1.0f, 1.0f}) {
            for (const float along : {-1.0f, 1.0f}) {
                const bool front = along < 0.0f;
                auto& wheelNode = node.addChild<Node3D>(front ? "Front" : "Rear");
                wheelNode.transform().setPosition({side * kHalfTrack, -kWheelDrop, along * kHalfBase});
                auto& wheel = wheelNode.addComponent<VehicleWheel>();
                wheel.setRadius(kWheelRadius);
                wheel.setMaxBrakeTorque(kBrakeTorque);
                wheel.setMaxSteerAngle(front ? 30.0f : 0.0f);
                wheel.setMaxHandbrakeTorque(front ? 0.0f : 4000.0f);
                wheel.setDriven(!front);
            }
        }

        return vehicle;
    }

    static Node3D& nodeOf(Component& component)
    {
        return static_cast<Node3D&>(*component.owner());
    }

    void run(float seconds, float frame = kFrame)
    {
        const int frames = static_cast<int>(std::lround(seconds / frame));
        for (int i = 0; i < frames; ++i) {
            scene.advance(frame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Vehicles: a car is built in a playing scene and not in an edited one")
{
    ground();
    Vehicle& vehicle = car();
    run(0.1f);
    CHECK(PhysicsWorldAccess::vehicleCount(*scene.system<PhysicsWorld>()) == 1);
    CHECK(vehicle.wheelCount() == 4);
    scene.setPlaying(false);
    run(0.1f);
    CHECK(PhysicsWorldAccess::vehicleCount(*scene.system<PhysicsWorld>()) == 0);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: a standing car rests with its wheels where their nodes were")
{
    ground();
    Vehicle& vehicle = car();
    const std::vector<VehicleWheel*> wheels = vehicle.wheels();
    REQUIRE(wheels.size() == 4);
    std::vector<Vec3> designed;
    for (VehicleWheel* wheel : wheels) {
        designed.push_back(nodeOf(*wheel).transform().position());
    }
    run(3.0f);
    for (std::size_t i = 0; i < wheels.size(); ++i) {
        CHECK(wheels[i]->isGrounded());
        const Vec3 position = nodeOf(*wheels[i]).transform().position();
        CHECK(glm::length(position - designed[i]) < 0.03f);
    }
    // Машина осела ровно настолько, чтобы колёса встали на землю.
    CHECK(nodeOf(vehicle).worldPosition().y == doctest::Approx(kWheelRadius + kWheelDrop).epsilon(0.05));
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: with throttle a car speeds up and shifts up at its RPM")
{
    ground();
    Vehicle& vehicle = car();
    run(0.5f);
    std::vector<int> gears;
    float rpmBeforeShift = 0.0f;
    float lastRpm = 0.0f;
    vehicle.onGearChanged
        .connect(
            vehicle,
            [&](int gear) {
                gears.push_back(gear);
                if (gear == 2) {
                    rpmBeforeShift = lastRpm;
                }
            }
        )
        .release();
    vehicle.setInput(1.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 60 * 8; ++i) {
        lastRpm = vehicle.rpm();
        scene.advance(kFrame);
    }
    CHECK(vehicle.speed() > 15.0f);
    CHECK(vehicle.gear() >= 2);
    REQUIRE(std::find(gears.begin(), gears.end(), 2) != gears.end());
    CHECK(rpmBeforeShift >= 0.95f * vehicle.shiftUpRpm());
    // Машина ехала вперёд, вдоль -Z узла.
    CHECK(nodeOf(vehicle).worldPosition().z < -20.0f);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: brakes stop a car within the distance their torque gives")
{
    ground();
    Vehicle& vehicle = car();
    vehicle.setInput(1.0f, 0.0f, 0.0f, 0.0f);
    while (vehicle.speed() < 15.0f) {
        scene.advance(kFrame);
    }
    const float speed = vehicle.speed();
    const float start = nodeOf(vehicle).worldPosition().z;
    vehicle.setInput(0.0f, 1.0f, 0.0f, 0.0f);
    run(6.0f);
    CHECK(std::abs(vehicle.speed()) < 0.1f);
    const float distance = start - nodeOf(vehicle).worldPosition().z;
    // Замедление - момент четырёх тормозов на радиусе, но не больше пика
    // трения шины (1.2 g).
    const float byBrakes = 4.0f * kBrakeTorque / kWheelRadius / kCarMass;
    const float deceleration = std::min(byBrakes, 1.2f * kGravity);
    const float expected = speed * speed / (2.0f * deceleration);
    CHECK(distance > 0.7f * expected);
    CHECK(distance < 1.6f * expected);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: steering to the right turns a moving car to the right")
{
    ground();
    Vehicle& vehicle = car();
    vehicle.setInput(0.5f, 0.0f, 1.0f, 0.0f);
    run(3.0f);
    const Vec3 forward = nodeOf(vehicle).worldForward();
    // Повернула вправо (к +X) больше чем на 45 градусов.
    CHECK(forward.x > std::sin(glm::radians(45.0f)));
    CHECK(nodeOf(vehicle).worldPosition().x > 2.0f);
    const std::vector<VehicleWheel*> wheels = vehicle.wheels();
    const auto steered = std::count_if(wheels.begin(), wheels.end(), [](const VehicleWheel* wheel) {
        return std::abs(wheel->steerAngle()) > 1.0f;
    });
    CHECK(steered == 2);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: the handbrake holds a car on a slope, and without it the car rolls")
{
    ground(10.0f);
    const Quat slope = glm::angleAxis(glm::radians(10.0f), Vec3(1.0f, 0.0f, 0.0f));
    Vehicle& vehicle = car(kWheelRadius + kWheelDrop + 0.05f, slope);
    vehicle.setInput(0.0f, 0.0f, 0.0f, 1.0f);
    run(1.0f);
    const Vec3 held = nodeOf(vehicle).worldPosition();
    run(3.0f);
    CHECK(glm::length(nodeOf(vehicle).worldPosition() - held) < 0.05f);

    vehicle.setInput(0.0f, 0.0f, 0.0f, 0.0f);
    run(3.0f);
    CHECK(glm::length(nodeOf(vehicle).worldPosition() - held) > 0.5f);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: a wheel off the ground reports no contact until it lands")
{
    ground();
    Vehicle& vehicle = car(3.0f);
    int landed = 0;
    vehicle.onWheelContact
        .connect(
            vehicle,
            [&](int /*wheel*/, bool grounded) {
                landed += grounded ? 1 : 0;
            }
        )
        .release();
    scene.advance(kFrame);
    for (const VehicleWheel* wheel : vehicle.wheels()) {
        CHECK_FALSE(wheel->isGrounded());
        CHECK(wheel->contactNode() == NodeRef{});
    }
    run(2.0f);
    for (const VehicleWheel* wheel : vehicle.wheels()) {
        CHECK(wheel->isGrounded());
        CHECK(wheel->contactNode() != NodeRef{});
    }
    CHECK(landed >= 4);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: a car speeds up the same at 20 and at 240 frames a second")
{
    std::vector<float> speeds;
    for (const float frame : {1.0f / 20.0f, 1.0f / 240.0f}) {
        Fixture fixture;
        fixture.ground();
        Vehicle& vehicle = fixture.car();
        // Машина успевает осесть и успокоиться: газ нажимается на стоящей.
        fixture.run(2.0f, frame);
        vehicle.setInput(1.0f, 0.0f, 0.0f, 0.0f);
        fixture.run(3.0f, frame);
        speeds.push_back(vehicle.speed());
    }
    CHECK(speeds[0] > 5.0f);
    CHECK(speeds[1] == doctest::Approx(speeds[0]).epsilon(0.05));
}
