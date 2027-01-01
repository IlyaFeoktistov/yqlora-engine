#include "yqlora/physics/Vehicle.hpp"

#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <functional>

namespace yqlora {

namespace {

// Меньше этого значения делают машину неустойчивой или бессмысленной.
constexpr float kMinRpm = 100.0f;
constexpr float kMinInertia = 0.01f;
constexpr float kMinRatio = 0.01f;
constexpr float kMinWheelSize = 0.01f;
constexpr float kMinTravel = 0.01f;
constexpr float kMinFrequency = 0.1f;
// Самоблокировка не бывает меньше 1: это колёса, крутящиеся одинаково.
constexpr float kMinLimitedSlip = 1.0f;

Curve linearCurve(std::initializer_list<std::pair<float, float>> points)
{
    Curve curve;
    for (const auto& [time, value] : points) {
        curve.keys.push_back({.time = time, .value = value, .tangent = CurveTangent::Linear});
    }

    return curve;
}

// Отрицательное в ноль.
float nonNegative(float value)
{
    return std::max(value, 0.0f);
}

} // namespace

Vehicle::Vehicle()
    // Момент обычного бензинового мотора: 80% на холостых, полный к двум
    // третям оборотов, спад к отсечке.
    : m_torqueCurve(linearCurve({{0.0f, 0.8f}, {0.66f, 1.0f}, {1.0f, 0.8f}}))
{
}

void Vehicle::setKind(VehicleKind kind)
{
    m_kind = kind;
    changed();
}

void Vehicle::setMaxLeanAngle(float degrees)
{
    m_maxLeanAngle = std::clamp(degrees, 0.0f, kMaxVehicleLeanAngle);
    changed();
}

void Vehicle::setEngineTorque(float torque)
{
    m_engineTorque = nonNegative(torque);
    changed();
}

void Vehicle::setTorqueCurve(const Curve& curve)
{
    m_torqueCurve = curve;
    changed();
}

void Vehicle::setMinRpm(float rpm)
{
    m_minRpm = std::max(rpm, kMinRpm);
    m_maxRpm = std::max(m_maxRpm, m_minRpm + kMinRpm);
    changed();
}

void Vehicle::setMaxRpm(float rpm)
{
    m_maxRpm = std::max(rpm, m_minRpm + kMinRpm);
    changed();
}

void Vehicle::setEngineInertia(float inertia)
{
    m_engineInertia = std::max(inertia, kMinInertia);
    changed();
}

void Vehicle::setGearbox(VehicleGearbox gearbox)
{
    m_gearbox = gearbox;
    changed();
}

void Vehicle::setGearRatios(const std::vector<float>& ratios)
{
    if (ratios.empty()) {
        return;
    }
    m_gearRatios.clear();
    for (const float ratio : ratios) {
        m_gearRatios.push_back(std::max(ratio, kMinRatio));
    }
    changed();
}

void Vehicle::setReverseRatio(float ratio)
{
    m_reverseRatio = std::min(ratio, -kMinRatio);
    changed();
}

void Vehicle::setShiftSeconds(float seconds)
{
    m_shiftSeconds = nonNegative(seconds);
    changed();
}

void Vehicle::setShiftUpRpm(float rpm)
{
    m_shiftUpRpm = std::max(rpm, kMinRpm);
    changed();
}

void Vehicle::setShiftDownRpm(float rpm)
{
    m_shiftDownRpm = std::max(rpm, kMinRpm);
    changed();
}

void Vehicle::setDifferentialRatio(float ratio)
{
    m_differentialRatio = std::max(ratio, kMinRatio);
    changed();
}

void Vehicle::setLimitedSlipRatio(float ratio)
{
    m_limitedSlipRatio = std::max(ratio, kMinLimitedSlip);
    changed();
}

void Vehicle::setFrontTorqueShare(float share)
{
    m_frontTorqueShare = std::clamp(share, 0.0f, 1.0f);
    changed();
}

void Vehicle::setAntiRollStiffness(float stiffness)
{
    m_antiRollStiffness = nonNegative(stiffness);
    changed();
}

void Vehicle::setInput(float throttle, float brake, float steering, float handbrake)
{
    m_throttle = std::clamp(throttle, -1.0f, 1.0f);
    m_brake = std::clamp(brake, 0.0f, 1.0f);
    m_steering = std::clamp(steering, -1.0f, 1.0f);
    m_handbrake = std::clamp(handbrake, 0.0f, 1.0f);
}

void Vehicle::shiftTo(int gear)
{
    m_requestedGear = std::clamp(gear, -1, static_cast<int>(m_gearRatios.size()));
    m_shiftRequested = true;
}

std::vector<VehicleWheel*> Vehicle::wheels() const
{
    std::vector<VehicleWheel*> found;
    const Node* node = owner();
    if (!node) {
        return found;
    }
    // Колёса своей машины: вглубь, но не под другой машиной.
    const std::function<void(const Node&)> collect = [&](const Node& current) {
        for (const auto& child : current.children()) {
            if (child->getComponents<Vehicle>().empty()) {
                for (VehicleWheel* wheel : child->getComponents<VehicleWheel>()) {
                    found.push_back(wheel);
                }
                collect(*child);
            }
        }
    };
    collect(*node);

    return found;
}

bool Vehicle::isTipped() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node && node->worldUp().y < std::cos(glm::radians(kVehicleTippedAngle));
}

bool Vehicle::recover()
{
    auto* node = dynamic_cast<Node3D*>(owner());
    if (!node || !isTipped()) {
        return false;
    }
    // Курс - по оси вперёд на плане; у машины, стоящей на носу, - по верху.
    const Vec3 forward = node->worldForward();
    const Vec3 heading = std::abs(forward.y) < 1.0f - math::kEpsilon ? forward : node->worldUp();
    const Pose upright{
        .position = node->worldPosition() + math::kWorldUp * kVehicleRecoverLift,
        .rotation = lookRotationOf(yawDegreesOf(heading), 0.0f),
    };
    node->setWorldMatrix(worldWithPose(node->worldMatrix(), upright));
    if (auto* body = node->getComponent<RigidBody>()) {
        body->setVelocity(Vec3(0.0f));
        body->setAngularVelocity(Vec3(0.0f));
    }

    return true;
}

int Vehicle::wheelCount() const
{
    return static_cast<int>(wheels().size());
}

ComponentRef<VehicleWheel> Vehicle::wheel(int index) const
{
    const std::vector<VehicleWheel*> all = wheels();
    if (index < 0 || index >= static_cast<int>(all.size())) {
        return {};
    }
    const VehicleWheel& found = *all[static_cast<std::size_t>(index)];

    return {found.owner()->id(), found.id()};
}

void Vehicle::changed()
{
    PhysicsWorldAccess::changed(*this);
}

void Vehicle::onEnterScene()
{
    PhysicsWorldAccess::changed(*this);
}

void Vehicle::onExitScene()
{
    PhysicsWorldAccess::left(*this);
}

VehicleWheel::VehicleWheel()
    // Шина на асфальте: трение растёт до пика при небольшом
    // проскальзывании и немного спадает при сильном.
    : m_longitudinalGrip(linearCurve({{0.0f, 0.0f}, {0.06f, 1.2f}, {0.2f, 1.0f}}))
    , m_lateralGrip(linearCurve({{0.0f, 0.0f}, {3.0f, 1.2f}, {20.0f, 1.0f}}))
{
}

void VehicleWheel::setRadius(float radius)
{
    m_radius = std::max(radius, kMinWheelSize);
    changed();
}

void VehicleWheel::setWidth(float width)
{
    m_width = std::max(width, kMinWheelSize);
    changed();
}

void VehicleWheel::setSuspensionTravel(float travel)
{
    m_suspensionTravel = std::max(travel, kMinTravel);
    changed();
}

void VehicleWheel::setSuspensionFrequency(float frequency)
{
    m_suspensionFrequency = std::max(frequency, kMinFrequency);
    changed();
}

void VehicleWheel::setSuspensionDamping(float damping)
{
    m_suspensionDamping = nonNegative(damping);
    changed();
}

void VehicleWheel::setMaxSteerAngle(float degrees)
{
    m_maxSteerAngle = std::clamp(degrees, 0.0f, kMaxVehicleSteerAngle);
    changed();
}

void VehicleWheel::setMaxBrakeTorque(float torque)
{
    m_maxBrakeTorque = nonNegative(torque);
    changed();
}

void VehicleWheel::setMaxHandbrakeTorque(float torque)
{
    m_maxHandbrakeTorque = nonNegative(torque);
    changed();
}

void VehicleWheel::setDriven(bool driven)
{
    m_driven = driven;
    changed();
}

void VehicleWheel::setLongitudinalGrip(const Curve& curve)
{
    m_longitudinalGrip = curve;
    changed();
}

void VehicleWheel::setLateralGrip(const Curve& curve)
{
    m_lateralGrip = curve;
    changed();
}

void VehicleWheel::changed()
{
    PhysicsWorldAccess::changed(*this);
}

void VehicleWheel::onEnterScene()
{
    PhysicsWorldAccess::changed(*this);
}

void VehicleWheel::onExitScene()
{
    PhysicsWorldAccess::changed(*this);
}

} // namespace yqlora
