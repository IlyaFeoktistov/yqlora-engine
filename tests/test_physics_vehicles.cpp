#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/debug/DebugLines.hpp>
#include <yqlora/debug/DebugRequest.hpp>
#include <yqlora/editor/VehicleBuilder.hpp>
#include <yqlora/gameplay/VehicleController.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsDebug.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsMaterialFile.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/Vehicle.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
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
constexpr float kGroundWidth = 40.0f;

// Тело машины: ящик size массы mass на высоте height, с Vehicle вида kind.
Vehicle& vehicleBody(Node3D& root, const char* name, VehicleKind kind, Vec3 size, float mass, float height)
{
    auto& node = root.addChild<Node3D>(name);
    node.transform().setPosition({0.0f, height, 0.0f});
    auto& body = node.addComponent<RigidBody>();
    body.setMass(mass);
    body.setInterpolation(false);
    node.addComponent<BoxCollider>().setSize(size);
    auto& vehicle = node.addComponent<Vehicle>();
    vehicle.setKind(kind);

    return vehicle;
}

VehicleWheel& addWheel(Vehicle& vehicle, Vec3 position, float radius)
{
    auto& node = vehicle.owner()->addChild<Node3D>("Wheel");
    node.transform().setPosition(position);
    auto& wheel = node.addComponent<VehicleWheel>();
    wheel.setRadius(radius);

    return wheel;
}

// Синус наклона вправо: насколько правая ось тела ушла вниз.
float leanRight(const Node3D& node)
{
    return -node.worldRight().y;
}

// Курс по плану, градусы: 0 - вдоль -Z, плюс - вправо.
float headingDegrees(const Node3D& node)
{
    const Vec3 forward = node.worldForward();

    return glm::degrees(std::atan2(forward.x, -forward.z));
}

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    // Неподвижная плита, верх которой на высоте 0, наклонённая на slope
    // градусов вокруг X (подъём в сторону -Z).
    // material - физический материал плиты (0 - по умолчанию).
    void ground(float slopeDegrees = 0.0f, ResourceId material = 0, float x = 0.0f)
    {
        auto& node = scene.root()->addChild<Node3D>("Ground");
        node.transform().setRotation(glm::angleAxis(glm::radians(slopeDegrees), Vec3(1.0f, 0.0f, 0.0f)));
        node.transform().setPosition({x, -0.5f, 0.0f});
        auto& collider = node.addComponent<BoxCollider>();
        collider.setSize({kGroundWidth, 1.0f, 400.0f});
        collider.setMaterial({material});
    }

    // Машина с задним приводом: колёса стоят на высоте своего радиуса над
    // землёй, если машина на высоте height.
    Vehicle& car(
        float height = kWheelRadius + kWheelDrop,
        const Quat& rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f),
        float x = 0.0f
    )
    {
        auto& node = scene.root()->addChild<Node3D>("Car");
        node.transform().setPosition({x, height, 0.0f});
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
    // Рулят два передних колеса, вправо - плюс, как у ввода руля.
    const auto steered = std::count_if(wheels.begin(), wheels.end(), [](const VehicleWheel* wheel) {
        return wheel->steerAngle() > 1.0f;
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

TEST_CASE_FIXTURE(Fixture, "Vehicles: a motorcycle stays up while moving and leans into a turn")
{
    ground();
    constexpr float kBikeWheel = 0.31f;
    // Низкое тело: центр масс у мотоцикла низко, как у настоящего.
    Vehicle& bike = vehicleBody(
        static_cast<Node3D&>(*scene.root()),
        "Bike",
        VehicleKind::Motorcycle,
        {0.3f, 0.2f, 1.2f},
        240.0f,
        0.4f
    );
    bike.setEngineTorque(150.0f);
    VehicleWheel& front = addWheel(bike, {0.0f, -0.09f, -0.75f}, kBikeWheel);
    front.setMaxSteerAngle(30.0f);
    front.setMaxBrakeTorque(500.0f);
    VehicleWheel& rear = addWheel(bike, {0.0f, -0.09f, 0.75f}, kBikeWheel);
    front.setWidth(0.05f);
    rear.setWidth(0.05f);
    rear.setDriven(true);
    rear.setMaxBrakeTorque(250.0f);
    Node3D& node = nodeOf(bike);

    bike.setInput(0.5f, 0.0f, 0.0f, 0.0f);
    run(3.0f);
    CHECK(node.worldUp().y > 0.95f);
    CHECK(bike.speed() > 5.0f);

    bike.setInput(0.3f, 0.0f, 0.4f, 0.0f);
    float lean = 0.0f;
    for (int i = 0; i < 90; ++i) {
        scene.advance(kFrame);
        lean = std::max(lean, leanRight(node));
        REQUIRE(node.worldUp().y > 0.5f);
    }
    CHECK(lean > std::sin(glm::radians(5.0f)));
    CHECK(headingDegrees(node) > 10.0f);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: a tracked vehicle drives on its tracks and turns in place without throttle")
{
    ground();
    constexpr float kRoad = 0.4f;
    Vehicle& tank = vehicleBody(
        static_cast<Node3D&>(*scene.root()),
        "Tank",
        VehicleKind::Tracked,
        {3.0f, 1.0f, 6.0f},
        6000.0f,
        0.9f
    );
    tank.setEngineTorque(1500.0f);
    for (const float side : {-1.4f, 1.4f}) {
        for (const float along : {-2.2f, -0.7f, 0.7f, 2.2f}) {
            VehicleWheel& wheel = addWheel(tank, {side, -0.5f, along}, kRoad);
            wheel.setMaxBrakeTorque(15000.0f);
            wheel.setDriven(along > 2.0f);
        }
    }
    Node3D& node = nodeOf(tank);
    run(1.0f);
    const Vec3 start = node.worldPosition();
    tank.setInput(0.0f, 0.0f, 1.0f, 0.0f);
    float turned = 0.0f;
    float heading = headingDegrees(node);
    for (int i = 0; i < 60 * 4; ++i) {
        scene.advance(kFrame);
        const float next = headingDegrees(node);
        // Через ±180 курс перескакивает: берётся короткая разница.
        turned += std::remainder(next - heading, 360.0f);
        heading = next;
    }
    CHECK(turned > 30.0f);
    CHECK(glm::length(node.worldPosition() - start) < 1.5f);

    tank.setInput(1.0f, 0.0f, 0.0f, 0.0f);
    run(4.0f);
    CHECK(tank.speed() > 2.0f);
}

namespace {

// Машины на двух плитах: слева лёд, справа материал по умолчанию.
struct IceFixture : Fixture {
    IceFixture()
    {
        REQUIRE(writePhysicsMaterialFile(directory / "ice.yphysmat", PhysicsMaterialData{.friction = 0.05f}));
        REQUIRE(Project::create(directory, "Game", registry));
        project.emplace(*Project::open(directory, registry));
        services.setProject(&*project);
        ice = project->resources().id("ice.yphysmat");
        REQUIRE(ice != 0);
    }

    ~IceFixture()
    {
        services.setProject(nullptr);
    }

    std::filesystem::path directory = test::freshDirectory("vehicle surfaces");
    std::optional<Project> project;
    ResourceId ice = 0;
};

// Путь торможения с 10 м/с на полном тормозе.
float brakingDistance(Fixture& fixture, Vehicle& vehicle)
{
    vehicle.setInput(1.0f, 0.0f, 0.0f, 0.0f);
    for (int i = 0; i < 60 * 30 && vehicle.speed() < 10.0f; ++i) {
        fixture.scene.advance(kFrame);
    }
    vehicle.setInput(0.0f, 1.0f, 0.0f, 0.0f);
    const float start = Fixture::nodeOf(vehicle).worldPosition().z;
    fixture.run(20.0f);

    return start - Fixture::nodeOf(vehicle).worldPosition().z;
}

} // namespace

TEST_CASE_FIXTURE(
    IceFixture,
    "Vehicles: the same car stops longer on ice than on the default ground and knows the surface"
)
{
    constexpr float kApart = kGroundWidth / 2.0f;
    ground(0.0f, ice, -kApart);
    ground(0.0f, 0, kApart);
    Vehicle& onIce = car(kWheelRadius + kWheelDrop, Quat(1.0f, 0.0f, 0.0f, 0.0f), -kApart);
    Vehicle& onGround = car(kWheelRadius + kWheelDrop, Quat(1.0f, 0.0f, 0.0f, 0.0f), kApart);
    run(1.0f);
    CHECK(onIce.wheels().front()->surface() == Ref<PhysicsMaterialData>{ice});
    CHECK(onGround.wheels().front()->surface() != Ref<PhysicsMaterialData>{ice});

    const float icy = brakingDistance(*this, onIce);
    const float normal = brakingDistance(*this, onGround);
    CHECK(normal > 1.0f);
    CHECK(icy > 3.0f * normal);
}

TEST_CASE("Vehicles: pedals brake at speed and drive backwards almost at a stop")
{
    // На ходу вперёд: газ - газ, тормоз - тормоз.
    CHECK(vehiclePedals(10.0f, 1.0f, 0.0f).throttle == 1.0f);
    CHECK(vehiclePedals(10.0f, 0.0f, 0.7f).brake == doctest::Approx(0.7f));
    CHECK(vehiclePedals(10.0f, 0.0f, 0.7f).throttle == 0.0f);
    // Почти стоит: тормоз - задний ход, обе педали - стоять.
    CHECK(vehiclePedals(0.2f, 0.0f, 0.5f).throttle == doctest::Approx(-0.5f));
    CHECK(vehiclePedals(0.0f, 1.0f, 1.0f).throttle == 0.0f);
    CHECK(vehiclePedals(0.0f, 1.0f, 1.0f).brake == 1.0f);
    // Едет назад: газ тормозит, тормоз - газ назад.
    CHECK(vehiclePedals(-5.0f, 0.6f, 0.0f).brake == doctest::Approx(0.6f));
    CHECK(vehiclePedals(-5.0f, 0.0f, 0.4f).throttle == doctest::Approx(-0.4f));
}

namespace {

// Машина с готовым управлением и клавиатурой.
struct DriveFixture : Fixture {
    DriveFixture()
    {
        settings.actions = defaultInputActions();
        ground();
        driven = &car();
        controller = &nodeOf(*driven).addComponent<VehicleController>();
    }

    void drive(float seconds, std::initializer_list<Key> keys)
    {
        const std::vector<Key> held(keys);
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kFrame)); ++i) {
            feeder.beginFrame();
            for (const Key key : held) {
                feeder.keyDown(key);
            }
            feeder.updateActions(settings);
            scene.advance(kFrame);
        }
        feeder.beginFrame();
        for (const Key key : held) {
            feeder.keyUp(key);
        }
        feeder.updateActions(settings);
    }

    InputSettings settings;
    InputFeeder feeder{input};
    Vehicle* driven = nullptr;
    VehicleController* controller = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(DriveFixture, "Vehicles: the controller drives from the keys, brakes first on S and then reverses")
{
    drive(4.0f, {Key::W});
    const float fast = driven->speed();
    CHECK(fast > 8.0f);
    drive(0.5f, {Key::S});
    CHECK(driven->speed() < fast);
    CHECK(driven->speed() > 0.0f);
    CHECK(driven->brake() > 0.0f);
    CHECK(driven->throttle() == 0.0f);
    drive(8.0f, {Key::S});
    CHECK(driven->speed() < -1.0f);

    controller->setInputEnabled(false);
    CHECK(driven->throttle() == 0.0f);
    drive(0.5f, {Key::W});
    CHECK(driven->throttle() == 0.0f);
}

TEST_CASE_FIXTURE(DriveFixture, "Vehicles: the controller steers gradually and less at high speed")
{
    controller->setHighSpeed(10.0f);
    controller->setHighSpeedSteer(0.3f);
    drive(1.0f / controller->steerRate() / 2.0f, {Key::D});
    // Полпути до упора за половину времени поворота руля.
    CHECK(driven->steering() == doctest::Approx(0.5f).epsilon(0.1));
    drive(5.0f, {Key::W});
    REQUIRE(driven->speed() > 10.0f);
    drive(0.5f, {Key::W, Key::D});
    CHECK(driven->steering() == doctest::Approx(0.3f).epsilon(0.05));
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: every preset of Create > Vehicle stands on its wheels and drives")
{
    ground();
    float x = -15.0f;
    for (const std::string_view name : EnumNames<editor::VehiclePreset>::names) {
        const editor::VehiclePreset preset = *enumFromName<editor::VehiclePreset>(name);
        std::unique_ptr<Node> built = editor::buildVehicle({.name = std::string(name), .preset = preset});
        auto& node = static_cast<Node3D&>(scene.root()->addChild(std::move(built)));
        node.transform().setPosition({x, editor::vehicleRideHeight(preset), 0.0f});
        x += 10.0f;
        // Готовое управление здесь не нужно: ввода нет.
        node.getComponents<VehicleController>().front()->setInputEnabled(false);
    }
    run(2.0f);
    std::vector<Vehicle*> vehicles;
    for (const auto& child : scene.root()->children()) {
        for (Vehicle* vehicle : child->getComponents<Vehicle>()) {
            vehicles.push_back(vehicle);
        }
    }
    REQUIRE(vehicles.size() == std::size(EnumNames<editor::VehiclePreset>::names));
    for (Vehicle* vehicle : vehicles) {
        INFO(vehicle->owner()->name());
        for (const VehicleWheel* wheel : vehicle->wheels()) {
            CHECK(wheel->isGrounded());
        }
        CHECK(nodeOf(*vehicle).worldUp().y > 0.95f);
        vehicle->setInput(1.0f, 0.0f, 0.0f, 0.0f);
    }
    run(4.0f);
    for (Vehicle* vehicle : vehicles) {
        INFO(vehicle->owner()->name());
        CHECK(vehicle->speed() > 2.0f);
        CHECK(nodeOf(*vehicle).worldUp().y > 0.9f);
    }
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: the debug channel draws the wheels only when shown")
{
    ground();
    car();
    run(0.5f);
    const DebugChannels none;
    DebugLines hidden;
    scene.drawDebug(hidden, {none});
    CHECK(hidden.tested().empty());
    const DebugChannels vehicles{std::string(kVehiclesDebugChannel)};
    DebugLines shown;
    scene.drawDebug(shown, {vehicles});
    CHECK_FALSE(shown.tested().empty());
}

TEST_CASE_FIXTURE(
    Fixture,
    "Vehicles: at 144 frames a second a moving car turns its wheels a little every frame, without stops and jumps"
)
{
    ground();
    Vehicle& vehicle = car();
    nodeOf(vehicle).getComponent<RigidBody>()->setInterpolation(true);
    vehicle.setInput(1.0f, 0.0f, 0.0f, 0.0f);
    run(2.0f);
    Node3D& wheel = nodeOf(*vehicle.wheels().front());
    constexpr float kFast = 1.0f / 144.0f;
    Quat previous = wheel.transform().rotation();
    std::vector<float> turns;
    for (int i = 0; i < 60; ++i) {
        scene.advance(kFast);
        const Quat now = wheel.transform().rotation();
        // Кратчайший угол: разница поворотов через полный оборот - не 350, а 10 градусов.
        const float turned = glm::degrees(glm::angle(glm::inverse(previous) * now));
        turns.push_back(std::min(turned, 360.0f - turned));
        previous = now;
    }
    const auto [least, most] = std::minmax_element(turns.begin(), turns.end());
    // Шаг физики - раз в 2.4 кадра: без сглаживания колесо то стоит, то прыгает.
    CHECK(*least > 0.0f);
    CHECK(*most < 3.0f * *least);
}

TEST_CASE_FIXTURE(Fixture, "Vehicles: the motorcycle preset has its frame above the axles and stays up in a turn")
{
    ground();
    const auto preset = editor::VehiclePreset::Motorcycle;
    std::unique_ptr<Node> built = editor::buildVehicle({.name = "Bike", .preset = preset});
    auto& node = static_cast<Node3D&>(scene.root()->addChild(std::move(built)));
    node.transform().setPosition({0.0f, editor::vehicleRideHeight(preset), 0.0f});
    node.getComponents<VehicleController>().front()->setInputEnabled(false);
    Vehicle& bike = *node.getComponent<Vehicle>();
    run(1.0f);
    // Низ рамы выше осей колёс.
    const auto* frame = node.getComponent<BoxCollider>();
    REQUIRE(frame);
    const float frameBottom = node.worldPosition().y - frame->size().y * 0.5f;
    for (const VehicleWheel* wheel : bike.wheels()) {
        CHECK(frameBottom > nodeOf(const_cast<VehicleWheel&>(*wheel)).worldPosition().y);
    }
    bike.setInput(0.6f, 0.0f, 0.0f, 0.0f);
    run(3.0f);
    bike.setInput(0.4f, 0.0f, 0.5f, 0.0f);
    for (int i = 0; i < 60 * 3; ++i) {
        scene.advance(kFrame);
        REQUIRE(node.worldUp().y > 0.5f);
    }
    CHECK(bike.speed() > 3.0f);
}

TEST_CASE_FIXTURE(
    DriveFixture,
    "Vehicles: F puts a car lying on its roof back on its wheels with its heading, and does nothing to a standing one"
)
{
    run(1.0f);
    Node3D& node = nodeOf(*driven);
    CHECK_FALSE(driven->isTipped());
    const Vec3 standing = node.worldPosition();
    drive(0.1f, {Key::F});
    run(0.5f);
    CHECK(glm::length(node.worldPosition() - standing) < 0.05f);

    // На крыше, носом на восток (+X).
    node.setWorldPosition(standing + Vec3(0.0f, 1.0f, 0.0f));
    node.transform().setRotation(
        glm::angleAxis(glm::radians(180.0f), Vec3(0.0f, 0.0f, 1.0f))
        * glm::angleAxis(glm::radians(-90.0f), Vec3(0.0f, 1.0f, 0.0f))
    );
    run(2.0f);
    REQUIRE(driven->isTipped());
    const Vec3 heading = node.worldForward();
    drive(0.1f, {Key::F});
    run(2.0f);
    CHECK_FALSE(driven->isTipped());
    CHECK(node.worldUp().y > 0.95f);
    for (const VehicleWheel* wheel : driven->wheels()) {
        CHECK(wheel->isGrounded());
    }
    // Курс остался: вперёд - туда же по плану.
    const Vec2 before = glm::normalize(Vec2(heading.x, heading.z));
    const Vec2 after = glm::normalize(Vec2(node.worldForward().x, node.worldForward().z));
    CHECK(glm::dot(before, after) > 0.95f);
}
