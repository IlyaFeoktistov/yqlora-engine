// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsVehicles.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/JoltMaterials.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/MotionProperties.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/MotorcycleController.h>
#include <Jolt/Physics/Vehicle/TrackedVehicleController.h>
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
// Гусеница скользит вбок легче, чем катится: трение поперёк - эта доля
// трения вдоль.
constexpr float kTrackLateralShare = 0.5f;
// Доля половины ширины колеса, скруглённая по краю: у мотоцикла - вся
// (колесо - скруглённый цилиндр), у остальных - как у Jolt по умолчанию.
constexpr float kRoundWheel = 1.0f;
constexpr float kFlatWheel = 0.1f;
// Гусеница внутри поворота на полном руле на ходу идёт с этой долей
// скорости наружной.
constexpr float kTrackInnerRatio = 0.4f;
// Пружина наклона мотоцикла: собственная частота, рад/с (около 2 Гц), и
// доля критического затухания - как у примера мотоцикла Jolt.
constexpr float kLeanFrequency = 12.5f;
constexpr float kLeanDampingRatio = 1.25f;
// Отладка: колесо - многоугольник из стольких отрезков; скользит колесо,
// у которого проскальзывание вдоль или поперёк больше этих; длина нормали
// касания, м.
constexpr int kWheelDebugSegments = 24;
constexpr float kSlidingLongitudinal = 0.2f;
constexpr float kSlidingLateralDegrees = 8.0f;
constexpr float kContactNormalLength = 0.3f;
constexpr float kContactMarkSize = 0.05f;
const Vec4 kGripColor(0.3f, 0.9f, 0.3f, 1.0f);
const Vec4 kSlideColor(1.0f, 0.25f, 0.2f, 1.0f);
const Vec4 kAirWheelColor(0.6f, 0.6f, 0.6f, 1.0f);
const Vec4 kSuspensionColor(1.0f, 0.8f, 0.2f, 1.0f);
const Vec4 kContactColor(0.3f, 0.8f, 1.0f, 1.0f);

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

// Наибольшее значение кривой: трение гусеницы по кривой шины колеса.
float peakOf(const Curve& curve)
{
    float peak = 0.0f;
    for (const CurveKey& key : curve.keys) {
        peak = std::max(peak, key.value);
    }

    return peak;
}

// Колесо, которое двигатель крутит; -1 - нет.
int drivenOrNone(int index, const std::vector<VehicleWheel*>& wheels)
{
    return index >= 0 && wheels[static_cast<std::size_t>(index)]->driven() ? index : -1;
}

// Колесо Jolt по колесу сцены в осях тела: у гусениц - с трением гусеницы,
// у остальных - с кривыми шины.
JPH::Ref<JPH::WheelSettings> wheelSettingsOf(
    VehicleKind kind,
    const VehicleWheel& wheel,
    const Vec3& position,
    float gravity
)
{
    JPH::Ref<JPH::WheelSettings> result;
    if (kind == VehicleKind::Tracked) {
        auto tracked = new JPH::WheelSettingsTV;
        tracked->mLongitudinalFriction = peakOf(wheel.longitudinalGrip());
        tracked->mLateralFriction = tracked->mLongitudinalFriction * kTrackLateralShare;
        result = tracked;
    } else {
        auto wheeled = new JPH::WheelSettingsWV;
        wheeled->mMaxSteerAngle = glm::radians(wheel.maxSteerAngle());
        wheeled->mMaxBrakeTorque = wheel.maxBrakeTorque();
        wheeled->mMaxHandBrakeTorque = wheel.maxHandbrakeTorque();
        wheeled->mLongitudinalFriction = linearCurveOf(wheel.longitudinalGrip());
        wheeled->mLateralFriction = lateralCurveOf(wheel.lateralGrip());
        result = wheeled;
    }
    // Просадка подвески под весом: g / w^2 при пружине с частотой w - от
    // массы она не зависит.
    const float omega = glm::two_pi<float>() * wheel.suspensionFrequency();
    const float sag = gravity / (omega * omega);
    const float travel = wheel.suspensionTravel();
    // Пружина короче хода не держит машину на месте стоянки: тогда её
    // удлиняет предварительный натяг.
    const float preload = std::max(sag - travel, 0.0f);
    const float restLength = std::clamp(travel - sag + preload, 0.0f, travel);
    // Крепление выше узла на длину подвески в покое: под весом колесо
    // встаёт туда, где стоит узел.
    result->mPosition = toJolt(position + kVehicleUp * restLength);
    result->mSuspensionDirection = toJolt(-kVehicleUp);
    result->mSteeringAxis = toJolt(kVehicleUp);
    result->mWheelUp = toJolt(kVehicleUp);
    result->mWheelForward = toJolt(kVehicleForward);
    result->mSuspensionMinLength = 0.0f;
    result->mSuspensionMaxLength = travel;
    result->mSuspensionPreloadLength = preload;
    result->mSuspensionSpring = JPH::SpringSettings(
        JPH::ESpringMode::FrequencyAndDamping,
        wheel.suspensionFrequency(),
        wheel.suspensionDamping()
    );
    result->mRadius = wheel.radius();
    result->mWidth = wheel.width();

    return result;
}

void fillPowertrain(
    const Vehicle& vehicle,
    JPH::VehicleEngineSettings& engine,
    JPH::VehicleTransmissionSettings& transmission
)
{
    engine.mMaxTorque = vehicle.engineTorque();
    engine.mMinRPM = vehicle.minRpm();
    engine.mMaxRPM = vehicle.maxRpm();
    engine.mInertia = vehicle.engineInertia();
    engine.mNormalizedTorque = linearCurveOf(vehicle.torqueCurve());
    transmission.mMode = vehicle.gearbox() == VehicleGearbox::Auto ? JPH::ETransmissionMode::Auto
                                                                   : JPH::ETransmissionMode::Manual;
    transmission.mGearRatios.assign(vehicle.gearRatios().begin(), vehicle.gearRatios().end());
    transmission.mReverseGearRatios = {vehicle.reverseRatio()};
    transmission.mSwitchTime = vehicle.shiftSeconds();
    transmission.mShiftUpRPM = vehicle.shiftUpRpm();
    transmission.mShiftDownRPM = vehicle.shiftDownRpm();
}

// Колёсная машина или мотоцикл: дифференциал на каждую пару ведущей оси;
// момент передней ведущей оси - frontTorqueShare, остальным поровну, а
// внутри оси - поровну парам; стабилизатор на каждую полную пару.
JPH::Ref<JPH::VehicleControllerSettings> wheeledControllerOf(
    const Vehicle& vehicle,
    const std::vector<PlacedWheel>& placed,
    const std::vector<VehicleWheel*>& wheels,
    JPH::VehicleAntiRollBars& antiRollBars
)
{
    JPH::WheeledVehicleControllerSettings* controller = nullptr;
    if (vehicle.kind() == VehicleKind::Motorcycle) {
        auto motorcycle = new JPH::MotorcycleControllerSettings;
        motorcycle->mMaxLeanAngle = glm::radians(vehicle.maxLeanAngle());
        controller = motorcycle;
    } else {
        controller = new JPH::WheeledVehicleControllerSettings;
    }
    fillPowertrain(vehicle, controller->mEngine, controller->mTransmission);
    controller->mDifferentialLimitedSlipRatio = vehicle.limitedSlipRatio();

    std::vector<std::vector<std::pair<int, int>>> drivenPairs;
    for (const Axle& axle : axlesOf(placed)) {
        std::vector<std::pair<int, int>> pairs;
        for (const auto& [left, right] : pairsOf(axle)) {
            const int drivenLeft = drivenOrNone(left, wheels);
            const int drivenRight = drivenOrNone(right, wheels);
            if (drivenLeft >= 0 || drivenRight >= 0) {
                pairs.emplace_back(drivenLeft, drivenRight);
            }
            if (left >= 0 && right >= 0 && vehicle.antiRollStiffness() > 0.0f) {
                JPH::VehicleAntiRollBar bar;
                bar.mLeftWheel = left;
                bar.mRightWheel = right;
                bar.mStiffness = vehicle.antiRollStiffness();
                antiRollBars.push_back(bar);
            }
        }
        if (!pairs.empty()) {
            drivenPairs.push_back(std::move(pairs));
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
            // Одно ведущее колесо пары (мотоцикл) получает весь её момент.
            if (left < 0) {
                differential.mLeftRightSplit = 1.0f;
            } else if (right < 0) {
                differential.mLeftRightSplit = 0.0f;
            }
            differential.mDifferentialRatio = vehicle.differentialRatio();
            differential.mLimitedSlipRatio = vehicle.limitedSlipRatio();
            differential.mEngineTorqueRatio = share / static_cast<float>(drivenPairs[axle].size());
            controller->mDifferentials.push_back(differential);
        }
    }

    return controller;
}

// Машина на гусеницах: колёса слева (X < 0) - левая гусеница, справа -
// правая; ведущее колесо гусеницы - первое ведущее (driven), без него -
// заднее; тормоз гусеницы - самый сильный из тормозов её колёс.
JPH::Ref<JPH::VehicleControllerSettings> trackedControllerOf(
    const Vehicle& vehicle,
    const std::vector<PlacedWheel>& placed,
    const std::vector<VehicleWheel*>& wheels
)
{
    auto controller = new JPH::TrackedVehicleControllerSettings;
    fillPowertrain(vehicle, controller->mEngine, controller->mTransmission);
    for (const JPH::ETrackSide side : {JPH::ETrackSide::Left, JPH::ETrackSide::Right}) {
        JPH::VehicleTrackSettings& track = controller->mTracks[static_cast<int>(side)];
        track.mWheels.clear();
        track.mDifferentialRatio = vehicle.differentialRatio();
        track.mMaxBrakeTorque = 0.0f;
        int driven = -1;
        int rearmost = -1;
        float rearmostForward = 0.0f;
        for (const PlacedWheel& wheel : placed) {
            if ((wheel.position.x < 0.0f) != (side == JPH::ETrackSide::Left)) {
                continue;
            }
            const VehicleWheel& component = *wheels[static_cast<std::size_t>(wheel.index)];
            track.mWheels.push_back(static_cast<JPH::uint>(wheel.index));
            track.mMaxBrakeTorque = std::max(track.mMaxBrakeTorque, component.maxBrakeTorque());
            if (driven < 0 && component.driven()) {
                driven = wheel.index;
            }
            const float forward = glm::dot(wheel.position, kVehicleForward);
            if (rearmost < 0 || forward < rearmostForward) {
                rearmost = wheel.index;
                rearmostForward = forward;
            }
        }
        track.mDrivenWheel = static_cast<JPH::uint>(std::max(driven >= 0 ? driven : rearmost, 0));
    }

    return controller;
}

// Пружина, которая держит мотоцикл в нужном наклоне, - по инерции тела
// вокруг оси хода: одна и та же частота и затухание у любого тела, иначе
// лёгкое раскачивается вразнос, а тяжёлое не поднимается.
void tuneLean(JPH::MotorcycleControllerSettings& controller, const JPH::Body& body)
{
    const JPH::Vec3 forward = toJolt(kVehicleForward);
    const JPH::Mat44 inverseInertia = body.GetMotionProperties()->GetLocalSpaceInverseInertia();
    const float inverseRoll = forward.Dot(inverseInertia.Multiply3x3(forward));
    if (inverseRoll <= 0.0f) {
        return;
    }
    const float roll = 1.0f / inverseRoll;
    controller.mLeanSpringConstant = roll * kLeanFrequency * kLeanFrequency;
    controller.mLeanSpringDamping = 2.0f * kLeanDampingRatio * roll * kLeanFrequency;
}

// Ввод гусениц: руль - разница скоростей гусениц. Без газа руль
// разворачивает на месте (гусеницы в разные стороны), на ходу внутренняя
// гусеница идёт медленнее; ручник - тот же тормоз.
void applyTrackedInput(const Vehicle& vehicle, JPH::TrackedVehicleController& controller)
{
    const float steering = vehicle.steering();
    float forward = vehicle.throttle();
    float left = 1.0f;
    float right = 1.0f;
    if (forward == 0.0f && steering != 0.0f) {
        forward = std::abs(steering);
        left = steering > 0.0f ? 1.0f : -1.0f;
        right = -left;
    } else {
        const float inner = 1.0f - std::abs(steering) * (1.0f - kTrackInnerRatio);
        (steering > 0.0f ? right : left) = inner;
    }
    controller.SetDriverInput(forward, left, right, std::max(vehicle.brake(), vehicle.handbrake()));
}

const JPH::VehicleEngine& engineOf(VehicleKind kind, const JPH::VehicleController& controller)
{
    if (kind == VehicleKind::Tracked) {
        return static_cast<const JPH::TrackedVehicleController&>(controller).GetEngine();
    }

    return static_cast<const JPH::WheeledVehicleController&>(controller).GetEngine();
}

JPH::VehicleTransmission& transmissionOf(VehicleKind kind, JPH::VehicleController& controller)
{
    if (kind == VehicleKind::Tracked) {
        return static_cast<JPH::TrackedVehicleController&>(controller).GetTransmission();
    }

    return static_cast<JPH::WheeledVehicleController&>(controller).GetTransmission();
}

// Ресурс физического материала под колесом с касанием; 0 - по умолчанию.
ResourceId surfaceOf(JPH::PhysicsSystem& system, const JPH::Wheel& wheel)
{
    JPH::BodyLockRead lock(system.GetBodyLockInterface(), wheel.GetContactBodyID());

    return lock.Succeeded() ? joltMaterialOf(lock.GetBody(), wheel.GetContactSubShapeID()).id() : 0;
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
        settings.mWheels.push_back(wheelSettingsOf(vehicle.kind(), wheel, position, gravity));
    }
    if (vehicle.kind() == VehicleKind::Tracked) {
        settings.mController = trackedControllerOf(vehicle, placed, wheels);
    } else {
        settings.mController = wheeledControllerOf(vehicle, placed, wheels, settings.mAntiRollBars);
    }
    entry.kind = vehicle.kind();

    {
        JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), body);
        if (!lock.Succeeded()) {
            entry.wheels.clear();

            return;
        }
        if (vehicle.kind() == VehicleKind::Motorcycle) {
            tuneLean(static_cast<JPH::MotorcycleControllerSettings&>(*settings.mController), lock.GetBody());
        }
        entry.constraint = new JPH::VehicleConstraint(lock.GetBody(), settings);
        // Мотоцикл катится на скруглённых колёсах: на наклоне он не встаёт на
        // ребро цилиндра.
        const float rounding = vehicle.kind() == VehicleKind::Motorcycle ? kRoundWheel : kFlatWheel;
        entry.tester = new JPH::VehicleCollisionTesterCastCylinder(lock.GetBody().GetObjectLayer(), rounding);
    }
    entry.constraint->SetVehicleCollisionTester(entry.tester);
    // Кривые шины - для материала с трением по умолчанию; другой материал
    // под колесом меняет их во столько раз, во сколько его трение больше.
    entry.constraint->SetCombineFriction([](JPH::uint /*wheel*/,
                                            float& longitudinal,
                                            float& lateral,
                                            const JPH::Body& surface,
                                            const JPH::SubShapeID& part) {
        const float scale = joltMaterialOf(surface, part).data().friction / kDefaultFriction;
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
        JPH::VehicleController& controller = *entry.constraint->GetController();
        if (entry.kind == VehicleKind::Tracked) {
            applyTrackedInput(vehicle, static_cast<JPH::TrackedVehicleController&>(controller));
        } else {
            static_cast<JPH::WheeledVehicleController&>(controller)
                .SetDriverInput(vehicle.throttle(), vehicle.steering(), vehicle.brake(), vehicle.handbrake());
        }
        if (vehicle.m_shiftRequested) {
            vehicle.m_shiftRequested = false;
            transmissionOf(entry.kind, *entry.constraint->GetController()).Set(vehicle.m_requestedGear, 1.0f);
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
        vehicle.m_rpm = engineOf(entry.kind, *entry.constraint->GetController()).GetCurrentRPM();
        const int gear = transmissionOf(entry.kind, *entry.constraint->GetController()).GetCurrentGear();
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
            const JPH::Wheel& joltWheel = *entry.constraint->GetWheel(static_cast<JPH::uint>(i));
            const bool grounded = joltWheel.HasContact();
            component.m_grounded = grounded;
            // Проскальзывание шины - только у колёс; гусеница его не считает.
            if (entry.kind != VehicleKind::Tracked) {
                const auto& tyre = static_cast<const JPH::WheelWV&>(joltWheel);
                component.m_longitudinalSlip = tyre.mLongitudinalSlip;
                component.m_lateralSlip = glm::degrees(tyre.mLateralSlip);
            }
            component.m_suspensionLength = joltWheel.GetSuspensionLength();
            // У Jolt плюс - влево, у руля сцены плюс - вправо.
            component.m_steerAngle = -glm::degrees(joltWheel.GetSteerAngle());
            if (grounded) {
                component.m_contactPoint = fromJolt(JPH::Vec3(joltWheel.GetContactPosition()));
                const NodeId owner = m_bodies.ownerOf(joltWheel.GetContactBodyID().GetIndexAndSequenceNumber());
                component.m_contactNode = NodeRef{owner};
                component.m_surface = {surfaceOf(m_system, joltWheel)};
            } else {
                const JPH::RMat44 world = entry.constraint->GetWheelWorldTransform(
                    static_cast<JPH::uint>(i),
                    kWheelModelRight,
                    kWheelModelUp
                );
                component.m_contactPoint = fromJolt(JPH::Vec3(world.GetTranslation()))
                                           - rotation * kVehicleUp * component.radius();
                component.m_contactNode = {};
                component.m_surface = {};
            }
            if (grounded != wheel.grounded) {
                wheel.grounded = grounded;
                const int index = static_cast<int>(i);
                events.emplace_back([&vehicle, index, grounded] {
                    vehicle.onWheelContact.emit(index, grounded);
                });
            }
        }
        sampleWheels(entry);
    }
    for (const auto& event : events) {
        event();
    }
}

void PhysicsVehicles::sampleWheels(Entry& entry)
{
    for (std::size_t i = 0; i < entry.wheels.size(); ++i) {
        Wheel& wheel = entry.wheels[i];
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
        wheel.previous = wheel.sampled ? wheel.current : inBody;
        wheel.current = inBody;
        wheel.sampled = true;
    }
}

void PhysicsVehicles::interpolate(float fraction)
{
    for (auto& [id, entry] : m_vehicles) {
        const auto* vehicleNode = entry.constraint ? dynamic_cast<const Node3D*>(entry.vehicle->owner()) : nullptr;
        if (!vehicleNode) {
            continue;
        }
        // Колесо ставится относительно узла машины, а не мира: узел машины
        // сглажен так же, и его родитель сдвинут вместе с ним, поэтому
        // местное положение узла выходит верным относительно тела.
        const Mat4 vehicleFrame = poseMatrix(poseOf(vehicleNode->worldMatrix()));
        for (const Wheel& wheel : entry.wheels) {
            auto* node = dynamic_cast<Node3D*>(wheel.component->owner());
            if (!node || !wheel.sampled) {
                continue;
            }
            const Pose pose = blendPoses(wheel.previous, wheel.current, fraction);
            node->setWorldMatrix(vehicleFrame * poseMatrix(pose) * glm::scale(Mat4(1.0f), wheel.scale));
        }
    }
}

} // namespace yqlora

namespace yqlora {

void PhysicsVehicles::drawDebug(DebugLines& lines) const
{
    const JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (const auto& [id, entry] : m_vehicles) {
        if (!entry.constraint) {
            continue;
        }
        JPH::RVec3 bodyPosition;
        JPH::Quat bodyRotation;
        bodies.GetPositionAndRotation(entry.body, bodyPosition, bodyRotation);
        const Vec3 origin = fromJolt(JPH::Vec3(bodyPosition));
        const Quat rotation = glm::normalize(fromJolt(bodyRotation));
        for (std::size_t i = 0; i < entry.wheels.size(); ++i) {
            const JPH::Wheel& wheel = *entry.constraint->GetWheel(static_cast<JPH::uint>(i));
            const VehicleWheel& component = *entry.wheels[i].component;
            const JPH::RMat44 world = entry.constraint->GetWheelWorldTransform(
                static_cast<JPH::uint>(i),
                kWheelModelRight,
                kWheelModelUp
            );
            const Vec3 center = fromJolt(JPH::Vec3(world.GetTranslation()));
            // Ось колеса - X модели: круг - в плоскости Y и Z.
            const Vec3 up = fromJolt(world.GetAxisY());
            const Vec3 forward = fromJolt(world.GetAxisZ());
            const bool sliding = std::abs(component.longitudinalSlip()) > kSlidingLongitudinal
                                 || std::abs(component.lateralSlip()) > kSlidingLateralDegrees;
            const DebugPen pen{.color = !wheel.HasContact() ? kAirWheelColor : (sliding ? kSlideColor : kGripColor)};
            const float radius = component.radius();
            Vec3 previous = center + up * radius;
            for (int segment = 1; segment <= kWheelDebugSegments; ++segment) {
                const float angle = glm::two_pi<float>() * static_cast<float>(segment) / kWheelDebugSegments;
                const Vec3 next = center + (up * std::cos(angle) + forward * std::sin(angle)) * radius;
                lines.line(previous, next, pen);
                previous = next;
            }
            const Vec3 attachment = origin + rotation * fromJolt(wheel.GetSettings()->mPosition);
            lines.line(attachment, center, DebugPen{.color = kSuspensionColor});
            if (wheel.HasContact()) {
                const Vec3 contact = fromJolt(JPH::Vec3(wheel.GetContactPosition()));
                lines.point(contact, kContactMarkSize, DebugPen{.color = kContactColor});
                lines.arrow(
                    contact,
                    contact + fromJolt(wheel.GetContactNormal()) * kContactNormalLength,
                    DebugPen{.color = kContactColor}
                );
            }
        }
    }
}

} // namespace yqlora
