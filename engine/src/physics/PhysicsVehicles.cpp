// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsVehicles.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/JoltMaterials.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace yqlora {

namespace {

// Оси машины в осях её тела: вперёд -Z, верх +Y, как у узлов сцены.
const Vec3 kVehicleForward{0.0f, 0.0f, -1.0f};
const Vec3 kVehicleUp{0.0f, 1.0f, 0.0f};
// Оси модели колеса, которыми Jolt отдаёт его поворот: ось - X, верх - Y.
const JPH::Vec3 kWheelModelRight = JPH::Vec3::sAxisX();
const JPH::Vec3 kWheelModelUp = JPH::Vec3::sAxisY();
// Точек ломаной Jolt на кривую сцепления или момента: кривая Эрмита
// сцены переходит в ломаную без заметной разницы.
constexpr int kCurveSamples = 16;

// Ломаная Jolt по кривой сцены между её первым и последним ключом.
JPH::LinearCurve linearCurveOf(const Curve& curve)
{
    JPH::LinearCurve result;
    if (curve.keys.empty()) {
        result.AddPoint(0.0f, 0.0f);

        return result;
    }
    const float first = curve.keys.front().time;
    const float last = curve.keys.back().time;
    if (last <= first) {
        result.AddPoint(first, curve.keys.front().value);

        return result;
    }
    result.Reserve(kCurveSamples + 1);
    for (int i = 0; i <= kCurveSamples; ++i) {
        const float time = first + (last - first) * static_cast<float>(i) / kCurveSamples;
        result.AddPoint(time, evaluate(curve, time));
    }

    return result;
}

// Сцепление поперёк в кривой - по градусам, Jolt ждёт радианы.
JPH::LinearCurve lateralCurveOf(const Curve& curve)
{
    JPH::LinearCurve result = linearCurveOf(curve);
    for (JPH::LinearCurve::Point& point : result.mPoints) {
        point.mX = glm::radians(point.mX);
    }

    return result;
}

Mat4 poseMatrix(const Pose& pose)
{
    return glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation);
}

// Колесо в осях тела: узел, где оно стоит, и его номер в списке колёс.
struct PlacedWheel {
    Vec3 position{0.0f};
    int index = 0;
};

// Колёса одной оси: левые и правые в порядке удаления от середины.
struct Axle {
    float forward = 0.0f;
    std::vector<PlacedWheel> left;
    std::vector<PlacedWheel> right;
};

// Оси по координате колёс вдоль машины, от передней к задней.
std::vector<Axle> axlesOf(const std::vector<PlacedWheel>& wheels)
{
    std::vector<Axle> axles;
    for (const PlacedWheel& wheel : wheels) {
        const float forward = glm::dot(wheel.position, kVehicleForward);
        auto found = std::find_if(axles.begin(), axles.end(), [&](const Axle& axle) {
            return std::abs(axle.forward - forward) < kVehicleAxleTolerance;
        });
        if (found == axles.end()) {
            axles.push_back({.forward = forward, .left = {}, .right = {}});
            found = axles.end() - 1;
        }
        (wheel.position.x < 0.0f ? found->left : found->right).push_back(wheel);
    }
    const auto byDistance = [](const PlacedWheel& a, const PlacedWheel& b) {
        return std::abs(a.position.x) < std::abs(b.position.x);
    };
    for (Axle& axle : axles) {
        std::sort(axle.left.begin(), axle.left.end(), byDistance);
        std::sort(axle.right.begin(), axle.right.end(), byDistance);
    }
    std::sort(axles.begin(), axles.end(), [](const Axle& a, const Axle& b) {
        return a.forward > b.forward;
    });

    return axles;
}

// Пары левое-правое оси; у недостающего колеса номер -1.
std::vector<std::pair<int, int>> pairsOf(const Axle& axle)
{
    std::vector<std::pair<int, int>> pairs;
    const std::size_t count = std::max(axle.left.size(), axle.right.size());
    for (std::size_t i = 0; i < count; ++i) {
        pairs.emplace_back(
            i < axle.left.size() ? axle.left[i].index : -1,
            i < axle.right.size() ? axle.right[i].index : -1
        );
    }

    return pairs;
}

// Колесо, которое двигатель крутит; -1 - нет.
int drivenOrNone(int index, const std::vector<VehicleWheel*>& wheels)
{
    return index >= 0 && wheels[static_cast<std::size_t>(index)]->driven() ? index : -1;
}

} // namespace

PhysicsVehicles::PhysicsVehicles(Scene& scene, JPH::PhysicsSystem& system, PhysicsBodies& bodies)
    : m_scene(scene)
    , m_system(system)
    , m_bodies(bodies)
{
    m_bodyRemovedListener = m_bodies.addBodyRemovedListener([this](JPH::BodyID id) {
        bodyRemoved(id);
    });
}

PhysicsVehicles::~PhysicsVehicles()
{
    m_bodies.removeBodyRemovedListener(m_bodyRemovedListener);
    for (auto& [id, entry] : m_vehicles) {
        remove(entry);
    }
}

void PhysicsVehicles::changed(Vehicle& vehicle)
{
    Entry& entry = m_vehicles[vehicle.id()];
    entry.vehicle = &vehicle;
    entry.dirty = true;
}

void PhysicsVehicles::left(const Vehicle& vehicle)
{
    const auto found = m_vehicles.find(vehicle.id());
    if (found == m_vehicles.end()) {
        return;
    }
    remove(found->second);
    m_vehicles.erase(found);
}

std::size_t PhysicsVehicles::vehicleCount() const
{
    return static_cast<std::size_t>(std::count_if(m_vehicles.begin(), m_vehicles.end(), [](const auto& item) {
        return item.second.constraint != nullptr;
    }));
}

void PhysicsVehicles::bodyRemoved(JPH::BodyID id)
{
    for (auto& [vehicleId, entry] : m_vehicles) {
        if (entry.constraint && entry.body == id) {
            remove(entry);
            // Тело перестроится, и машина - вслед за ним.
            entry.dirty = true;
        }
    }
}

void PhysicsVehicles::remove(Entry& entry)
{
    if (entry.constraint) {
        m_system.RemoveStepListener(entry.constraint);
        m_system.RemoveConstraint(entry.constraint);
        entry.constraint = nullptr;
    }
    entry.tester = nullptr;
    entry.body = JPH::BodyID();
    entry.wheels.clear();
}

void PhysicsVehicles::sync()
{
    if (!m_scene.playing()) {
        for (auto& [id, entry] : m_vehicles) {
            remove(entry);
        }

        return;
    }
    for (auto& [id, entry] : m_vehicles) {
        Vehicle& vehicle = *entry.vehicle;
        Node* node = vehicle.owner();
        const JPH::BodyID body = node && vehicle.activeAndEnabled() ? m_bodies.bodyOf(node->id()) : JPH::BodyID();
        if (body.IsInvalid()) {
            remove(entry);
            continue;
        }
        if (entry.constraint && !entry.dirty && entry.body == body) {
            continue;
        }
        remove(entry);
        build(entry, body);
    }
}

void PhysicsVehicles::build(Entry& entry, JPH::BodyID body)
{
    entry.dirty = false;
    Vehicle& vehicle = *entry.vehicle;
    std::vector<VehicleWheel*> wheels;
    for (VehicleWheel* wheel : vehicle.wheels()) {
        if (wheel->activeAndEnabled() && dynamic_cast<Node3D*>(wheel->owner())) {
            wheels.push_back(wheel);
        }
    }
    if (wheels.empty()) {
        return;
    }
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    if (bodies.GetMotionType(body) != JPH::EMotionType::Dynamic) {
        log::warn("Physics: the vehicle on node '{}' needs a Dynamic RigidBody", vehicle.owner()->name());

        return;
    }
    JPH::RVec3 joltPosition;
    JPH::Quat joltRotation;
    bodies.GetPositionAndRotation(body, joltPosition, joltRotation);
    const Pose bodyPose{fromJolt(JPH::Vec3(joltPosition)), glm::normalize(fromJolt(joltRotation))};
    const Quat toBody = glm::inverse(bodyPose.rotation);

    // Просадка подвески под весом: g / w^2 при пружине с частотой w - от
    // массы она не зависит.
    const float gravity = m_system.GetGravity().Length();
    JPH::VehicleConstraintSettings settings;
    settings.mUp = toJolt(kVehicleUp);
    settings.mForward = toJolt(kVehicleForward);
    std::vector<PlacedWheel> placed;
    for (std::size_t i = 0; i < wheels.size(); ++i) {
        const VehicleWheel& wheel = *wheels[i];
        const Mat4& world = static_cast<const Node3D*>(wheel.owner())->worldMatrix();
        const Pose pose = poseOf(world);
        const Vec3 position = toBody * (pose.position - bodyPose.position);
        placed.push_back({position, static_cast<int>(i)});
        entry.wheels.push_back({
            .component = wheels[i],
            .rest = glm::normalize(toBody * pose.rotation),
            .scale = axisScaleOf(world),
        });

        auto joltWheel = new JPH::WheelSettingsWV;
        const float omega = glm::two_pi<float>() * wheel.suspensionFrequency();
        const float sag = gravity / (omega * omega);
        const float travel = wheel.suspensionTravel();
        // Пружина короче хода не держит машину на месте стоянки: тогда её
        // удлиняет предварительный натяг.
        const float preload = std::max(sag - travel, 0.0f);
        const float restLength = std::clamp(travel - sag + preload, 0.0f, travel);
        // Крепление выше узла на длину подвески в покое: под весом колесо
        // встаёт туда, где стоит узел.
        joltWheel->mPosition = toJolt(position + kVehicleUp * restLength);
        joltWheel->mSuspensionDirection = toJolt(-kVehicleUp);
        joltWheel->mSteeringAxis = toJolt(kVehicleUp);
        joltWheel->mWheelUp = toJolt(kVehicleUp);
        joltWheel->mWheelForward = toJolt(kVehicleForward);
        joltWheel->mSuspensionMinLength = 0.0f;
        joltWheel->mSuspensionMaxLength = travel;
        joltWheel->mSuspensionPreloadLength = preload;
        joltWheel->mSuspensionSpring = JPH::SpringSettings(
            JPH::ESpringMode::FrequencyAndDamping,
            wheel.suspensionFrequency(),
            wheel.suspensionDamping()
        );
        joltWheel->mRadius = wheel.radius();
        joltWheel->mWidth = wheel.width();
        joltWheel->mMaxSteerAngle = glm::radians(wheel.maxSteerAngle());
        joltWheel->mMaxBrakeTorque = wheel.maxBrakeTorque();
        joltWheel->mMaxHandBrakeTorque = wheel.maxHandbrakeTorque();
        joltWheel->mLongitudinalFriction = linearCurveOf(wheel.longitudinalGrip());
        joltWheel->mLateralFriction = lateralCurveOf(wheel.lateralGrip());
        settings.mWheels.push_back(joltWheel);
    }

    auto controller = new JPH::WheeledVehicleControllerSettings;
    controller->mEngine.mMaxTorque = vehicle.engineTorque();
    controller->mEngine.mMinRPM = vehicle.minRpm();
    controller->mEngine.mMaxRPM = vehicle.maxRpm();
    controller->mEngine.mInertia = vehicle.engineInertia();
    controller->mEngine.mNormalizedTorque = linearCurveOf(vehicle.torqueCurve());
    JPH::VehicleTransmissionSettings& transmission = controller->mTransmission;
    transmission.mMode = vehicle.gearbox() == VehicleGearbox::Auto ? JPH::ETransmissionMode::Auto
                                                                   : JPH::ETransmissionMode::Manual;
    transmission.mGearRatios.assign(vehicle.gearRatios().begin(), vehicle.gearRatios().end());
    transmission.mReverseGearRatios = {vehicle.reverseRatio()};
    transmission.mSwitchTime = vehicle.shiftSeconds();
    transmission.mShiftUpRPM = vehicle.shiftUpRpm();
    transmission.mShiftDownRPM = vehicle.shiftDownRpm();
    controller->mDifferentialLimitedSlipRatio = vehicle.limitedSlipRatio();

    // Дифференциал на каждую пару ведущей оси; момент: передней ведущей оси
    // - frontTorqueShare, остальным поровну, а внутри оси - поровну парам.
    const std::vector<Axle> axles = axlesOf(placed);
    std::vector<std::vector<std::pair<int, int>>> drivenPairs;
    for (const Axle& axle : axles) {
        std::vector<std::pair<int, int>> pairs;
        for (const auto& [left, right] : pairsOf(axle)) {
            const int drivenLeft = drivenOrNone(left, wheels);
            const int drivenRight = drivenOrNone(right, wheels);
            if (drivenLeft >= 0 || drivenRight >= 0) {
                pairs.emplace_back(drivenLeft, drivenRight);
            }
        }
        if (!pairs.empty()) {
            drivenPairs.push_back(std::move(pairs));
        }
        if (vehicle.antiRollStiffness() > 0.0f) {
            for (const auto& [left, right] : pairsOf(axle)) {
                if (left >= 0 && right >= 0) {
                    JPH::VehicleAntiRollBar bar;
                    bar.mLeftWheel = left;
                    bar.mRightWheel = right;
                    bar.mStiffness = vehicle.antiRollStiffness();
                    settings.mAntiRollBars.push_back(bar);
                }
            }
        }
    }
    for (std::size_t axle = 0; axle < drivenPairs.size(); ++axle) {
        float share = 1.0f;
        if (drivenPairs.size() > 1) {
            share = axle == 0 ? vehicle.frontTorqueShare()
                              : (1.0f - vehicle.frontTorqueShare()) / static_cast<float>(drivenPairs.size() - 1);
        }
        for (const auto& [left, right] : drivenPairs[axle]) {
            JPH::VehicleDifferentialSettings differential;
            differential.mLeftWheel = left;
            differential.mRightWheel = right;
            differential.mDifferentialRatio = vehicle.differentialRatio();
            differential.mLimitedSlipRatio = vehicle.limitedSlipRatio();
            differential.mEngineTorqueRatio = share / static_cast<float>(drivenPairs[axle].size());
            controller->mDifferentials.push_back(differential);
        }
    }
    settings.mController = controller;

    {
        JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), body);
        if (!lock.Succeeded()) {
            entry.wheels.clear();

            return;
        }
        entry.constraint = new JPH::VehicleConstraint(lock.GetBody(), settings);
        entry.tester = new JPH::VehicleCollisionTesterCastCylinder(lock.GetBody().GetObjectLayer());
    }
    entry.constraint->SetVehicleCollisionTester(entry.tester);
    // Кривые шины - для материала с трением по умолчанию; другой материал
    // под колесом меняет их во столько раз, во сколько его трение больше.
    entry.constraint->SetCombineFriction([](JPH::uint /*wheel*/,
                                            float& longitudinal,
                                            float& lateral,
                                            const JPH::Body& surface,
                                            const JPH::SubShapeID& part) {
        const float scale = joltMaterialOf(surface, part).friction / kDefaultFriction;
        longitudinal *= scale;
        lateral *= scale;
    });
    m_system.AddConstraint(entry.constraint);
    m_system.AddStepListener(entry.constraint);
    entry.body = body;
    for (std::size_t i = 0; i < entry.wheels.size(); ++i) {
        const JPH::Mat44 transform = entry.constraint->GetWheelLocalTransform(
            static_cast<JPH::uint>(i),
            kWheelModelRight,
            kWheelModelUp
        );
        entry.wheels[i].joltRest = glm::normalize(fromJolt(transform.GetQuaternion()));
    }
}

void PhysicsVehicles::beforeStep()
{
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (auto& [id, entry] : m_vehicles) {
        if (!entry.constraint) {
            continue;
        }
        Vehicle& vehicle = *entry.vehicle;
        auto& controller = static_cast<JPH::WheeledVehicleController&>(*entry.constraint->GetController());
        controller.SetDriverInput(vehicle.throttle(), vehicle.steering(), vehicle.brake(), vehicle.handbrake());
        if (vehicle.m_shiftRequested) {
            vehicle.m_shiftRequested = false;
            controller.GetTransmission().Set(vehicle.m_requestedGear, 1.0f);
        }
        // Спящее тело ввода не слышит.
        const bool input = vehicle.throttle() != 0.0f || vehicle.steering() != 0.0f || vehicle.brake() != 0.0f
                           || vehicle.handbrake() != 0.0f;
        if (input) {
            bodies.ActivateBody(entry.body);
        }
    }
}

void PhysicsVehicles::afterStep()
{
    // События - после всех машин: обработчик может менять сцену.
    std::vector<std::function<void()>> events;
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (auto& [id, entry] : m_vehicles) {
        if (!entry.constraint) {
            continue;
        }
        Vehicle& vehicle = *entry.vehicle;
        const auto& controller = static_cast<const JPH::WheeledVehicleController&>(*entry.constraint->GetController());
        vehicle.m_rpm = controller.GetEngine().GetCurrentRPM();
        const int gear = controller.GetTransmission().GetCurrentGear();
        if (gear != vehicle.m_gear) {
            vehicle.m_gear = gear;
            events.emplace_back([&vehicle, gear] {
                vehicle.onGearChanged.emit(gear);
            });
        }
        const Quat rotation = glm::normalize(fromJolt(bodies.GetRotation(entry.body)));
        vehicle.m_speed = glm::dot(fromJolt(bodies.GetLinearVelocity(entry.body)), rotation * kVehicleForward);

        for (std::size_t i = 0; i < entry.wheels.size(); ++i) {
            Wheel& wheel = entry.wheels[i];
            VehicleWheel& component = *wheel.component;
            const auto& joltWheel = static_cast<const JPH::WheelWV&>(
                *entry.constraint->GetWheel(static_cast<JPH::uint>(i))
            );
            const bool grounded = joltWheel.HasContact();
            component.m_grounded = grounded;
            component.m_longitudinalSlip = joltWheel.mLongitudinalSlip;
            component.m_lateralSlip = glm::degrees(joltWheel.mLateralSlip);
            component.m_suspensionLength = joltWheel.GetSuspensionLength();
            component.m_steerAngle = glm::degrees(joltWheel.GetSteerAngle());
            if (grounded) {
                component.m_contactPoint = fromJolt(JPH::Vec3(joltWheel.GetContactPosition()));
                const NodeId owner = m_bodies.ownerOf(joltWheel.GetContactBodyID().GetIndexAndSequenceNumber());
                component.m_contactNode = NodeRef{owner};
            } else {
                const JPH::RMat44 world = entry.constraint->GetWheelWorldTransform(
                    static_cast<JPH::uint>(i),
                    kWheelModelRight,
                    kWheelModelUp
                );
                component.m_contactPoint = fromJolt(JPH::Vec3(world.GetTranslation()))
                                           - rotation * kVehicleUp * component.radius();
                component.m_contactNode = {};
            }
            if (grounded != wheel.grounded) {
                wheel.grounded = grounded;
                const int index = static_cast<int>(i);
                events.emplace_back([&vehicle, index, grounded] {
                    vehicle.onWheelContact.emit(index, grounded);
                });
            }
        }
        placeWheels(entry);
    }
    for (const auto& event : events) {
        event();
    }
}

void PhysicsVehicles::placeWheels(Entry& entry)
{
    const auto* vehicleNode = dynamic_cast<const Node3D*>(entry.vehicle->owner());
    if (!vehicleNode) {
        return;
    }
    // Колесо ставится относительно узла машины, а не мира: узел машины
    // может ещё стоять в сглаженном положении прошлого кадра.
    const Mat4 vehicleFrame = poseMatrix(poseOf(vehicleNode->worldMatrix()));
    for (std::size_t i = 0; i < entry.wheels.size(); ++i) {
        const Wheel& wheel = entry.wheels[i];
        auto* node = dynamic_cast<Node3D*>(wheel.component->owner());
        if (!node) {
            continue;
        }
        const JPH::Mat44 transform = entry.constraint->GetWheelLocalTransform(
            static_cast<JPH::uint>(i),
            kWheelModelRight,
            kWheelModelUp
        );
        const Quat turn = glm::normalize(fromJolt(transform.GetQuaternion()));
        const Pose inBody{
            fromJolt(transform.GetTranslation()),
            glm::normalize(turn * glm::inverse(wheel.joltRest) * wheel.rest),
        };
        // Родитель колеса сдвинут вместе с узлом машины, поэтому местное
        // положение узла выходит верным относительно тела.
        node->setWorldMatrix(vehicleFrame * poseMatrix(inBody) * glm::scale(Mat4(1.0f), wheel.scale));
    }
}

} // namespace yqlora
