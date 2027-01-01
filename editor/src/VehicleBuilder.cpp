#include "yqlora/editor/VehicleBuilder.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/editor/Snapping.hpp"
#include "yqlora/gameplay/VehicleController.hpp"
#include "yqlora/physics/BoxCollider.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <string>
#include <vector>

namespace yqlora::editor {

namespace {

// Встроенный цилиндр: радиус 0.5, высота 2 вдоль Y.
constexpr float kCylinderRadius = 0.5f;
constexpr float kCylinderHeight = 2.0f;
constexpr float kQuarterTurnDegrees = 90.0f;

// Колесо заготовки в осях машины (вперёд -Z).
struct WheelPlan {
    Vec3 position{0.0f};
    float steer = 0.0f;
    bool driven = false;
    float handbrake = 0.0f;
};

struct Preset {
    VehicleKind kind = VehicleKind::Wheeled;
    Vec3 bodySize{1.0f};
    float mass = 1.0f;
    float engineTorque = 0.0f;
    float maxRpm = 6000.0f;
    float shiftUpRpm = 4000.0f;
    float antiRoll = 0.0f;
    float wheelRadius = 0.3f;
    float wheelWidth = 0.2f;
    float brake = 0.0f;
    std::vector<WheelPlan> wheels;
};

// Две пары колёс: передние рулят, задние ведущие и с ручником.
std::vector<WheelPlan> fourWheels(float halfTrack, float height, float front, float rear, float steer, float handbrake)
{
    std::vector<WheelPlan> wheels;
    for (const float side : {-halfTrack, halfTrack}) {
        wheels.push_back({.position = {side, height, front}, .steer = steer});
        wheels.push_back({.position = {side, height, rear}, .driven = true, .handbrake = handbrake});
    }

    return wheels;
}

Preset presetOf(VehiclePreset preset)
{
    switch (preset) {
    case VehiclePreset::Car:
        return {
            .bodySize = {1.8f, 0.6f, 4.2f},
            .mass = 1400.0f,
            .engineTorque = 350.0f,
            .antiRoll = 1500.0f,
            .wheelRadius = 0.34f,
            .wheelWidth = 0.22f,
            .brake = 1500.0f,
            .wheels = fourWheels(0.78f, -0.35f, -1.35f, 1.35f, 35.0f, 4000.0f),
        };
    case VehiclePreset::Truck: {
        std::vector<WheelPlan> wheels;
        for (const float side : {-1.05f, 1.05f}) {
            wheels.push_back({.position = {side, -0.6f, -2.4f}, .steer = 30.0f});
            for (const float rear : {1.6f, 2.8f}) {
                wheels.push_back({.position = {side, -0.6f, rear}, .driven = true, .handbrake = 8000.0f});
            }
        }

        return {
            .bodySize = {2.4f, 1.4f, 7.0f},
            .mass = 6000.0f,
            .engineTorque = 1500.0f,
            .maxRpm = 3500.0f,
            .shiftUpRpm = 2500.0f,
            .antiRoll = 6000.0f,
            .wheelRadius = 0.5f,
            .wheelWidth = 0.35f,
            .brake = 5000.0f,
            .wheels = std::move(wheels),
        };
    }
    case VehiclePreset::Motorcycle:
        return {
            .kind = VehicleKind::Motorcycle,
            // Рама над осями колёс: середина на 0.8 м, низ выше осей.
            .bodySize = {0.35f, 0.45f, 1.3f},
            .mass = 240.0f,
            .engineTorque = 150.0f,
            .maxRpm = 10000.0f,
            .shiftUpRpm = 8000.0f,
            .wheelRadius = 0.31f,
            .wheelWidth = 0.06f,
            .brake = 500.0f,
            .wheels = {
                {.position = {0.0f, -0.49f, -0.75f}, .steer = 30.0f},
                {.position = {0.0f, -0.49f, 0.75f}, .driven = true},
            },
        };
    case VehiclePreset::Tank: {
        std::vector<WheelPlan> wheels;
        for (const float side : {-1.4f, 1.4f}) {
            for (const float along : {-2.2f, -0.7f, 0.7f, 2.2f}) {
                wheels.push_back({.position = {side, -0.5f, along}, .driven = along > 2.0f});
            }
        }

        return {
            .kind = VehicleKind::Tracked,
            .bodySize = {3.0f, 1.0f, 6.0f},
            .mass = 6000.0f,
            .engineTorque = 1500.0f,
            .wheelRadius = 0.4f,
            .wheelWidth = 0.5f,
            .brake = 15000.0f,
            .wheels = std::move(wheels),
        };
    }
    }

    return {};
}

std::unique_ptr<Node3D> meshNode(const std::string& name, ResourceId mesh)
{
    auto node = std::make_unique<Node3D>(name);
    node->addComponent<MeshRenderer>().setMesh({mesh});

    return node;
}

} // namespace

float vehicleRideHeight(VehiclePreset preset)
{
    const Preset plan = presetOf(preset);

    return plan.wheels.empty() ? 0.0f : plan.wheelRadius - plan.wheels.front().position.y;
}

std::unique_ptr<Node> buildVehicle(const VehicleSettings& settings)
{
    const Preset plan = presetOf(settings.preset);
    auto root = std::make_unique<Node3D>(settings.name);
    root->addComponent<RigidBody>().setMass(plan.mass);
    root->addComponent<BoxCollider>().setSize(plan.bodySize);
    auto& vehicle = root->addComponent<Vehicle>();
    vehicle.setKind(plan.kind);
    vehicle.setEngineTorque(plan.engineTorque);
    vehicle.setMaxRpm(plan.maxRpm);
    vehicle.setShiftUpRpm(plan.shiftUpRpm);
    vehicle.setAntiRollStiffness(plan.antiRoll);
    root->addComponent<VehicleController>();

    std::unique_ptr<Node3D> body = meshNode("Body", builtin::kCubeMesh);
    body->transform().setScale(plan.bodySize);
    root->addChild(std::move(body));

    int number = 1;
    for (const WheelPlan& placed : plan.wheels) {
        auto wheelNode = std::make_unique<Node3D>("Wheel" + std::to_string(number++));
        wheelNode->transform().setPosition(placed.position);
        auto& wheel = wheelNode->addComponent<VehicleWheel>();
        wheel.setRadius(plan.wheelRadius);
        wheel.setWidth(plan.wheelWidth);
        wheel.setMaxSteerAngle(placed.steer);
        wheel.setDriven(placed.driven);
        wheel.setMaxBrakeTorque(plan.brake);
        wheel.setMaxHandbrakeTorque(placed.handbrake);
        // Цилиндр лёг осью поперёк машины (вдоль X).
        std::unique_ptr<Node3D> model = meshNode("Model", builtin::kCylinderMesh);
        model->transform().setRotation(glm::angleAxis(glm::radians(kQuarterTurnDegrees), Vec3(0.0f, 0.0f, 1.0f)));
        model->transform().setScale({
            plan.wheelRadius / kCylinderRadius,
            plan.wheelWidth / kCylinderHeight,
            plan.wheelRadius / kCylinderRadius,
        });
        wheelNode->addChild(std::move(model));
        root->addChild(std::move(wheelNode));
    }

    return root;
}

Node* createVehicle(EditorSession& session, const VehicleSettings& settings, const SnapSettings& snap)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    std::unique_ptr<Node> vehicle = buildVehicle(settings);
    const Vec3 ground = dropPoint(scene, session.viewRay(), snap);
    const Vec3 point = ground + math::kWorldUp * vehicleRideHeight(settings.preset);
    auto& node = static_cast<Node3D&>(*vehicle);
    if (const auto* parent = dynamic_cast<const Node3D*>(scene.root())) {
        node.transform().setPosition(parent->toLocal(point));
    } else {
        node.transform().setPosition(point);
    }

    return session.editing().addBranch(std::move(vehicle), nullptr);
}

} // namespace yqlora::editor
