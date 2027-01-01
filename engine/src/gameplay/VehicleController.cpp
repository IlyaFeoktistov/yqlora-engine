#include "yqlora/gameplay/VehicleController.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace yqlora {

namespace {

// Весь ход руля: от упора влево (-1) до упора вправо (1).
constexpr float kFullSteerSwing = 2.0f;

} // namespace

VehiclePedals vehiclePedals(float speed, float throttle, float brake)
{
    if (speed > kVehicleStopSpeed) {
        return {throttle, brake};
    }
    if (speed < -kVehicleStopSpeed) {
        // Едет назад: тормоз - газ назад, газ - тормоз.
        return {-brake, throttle};
    }
    // Почти стоит: газ - вперёд, тормоз - назад; обе - стоять на месте.
    if (throttle > 0.0f && brake > 0.0f) {
        return {0.0f, std::max(throttle, brake)};
    }

    return {throttle > 0.0f ? throttle : -brake, 0.0f};
}

void VehicleController::setInputEnabled(bool enabled)
{
    m_inputEnabled = enabled;
    if (!enabled) {
        m_steer = 0.0f;
        if (Vehicle* driven = vehicle()) {
            driven->setInput(0.0f, 0.0f, 0.0f, 0.0f);
        }
    }
}

void VehicleController::setSteerRate(float rate)
{
    m_steerRate = std::max(rate, 0.0f);
}

void VehicleController::setHighSpeed(float speed)
{
    m_highSpeed = std::max(speed, 0.0f);
}

void VehicleController::setHighSpeedSteer(float share)
{
    m_highSpeedSteer = std::clamp(share, 0.0f, 1.0f);
}

Vehicle* VehicleController::vehicle() const
{
    const Node* node = owner();
    if (!node) {
        return nullptr;
    }
    const std::vector<Vehicle*> vehicles = node->getComponents<Vehicle>();

    return vehicles.empty() ? nullptr : vehicles.front();
}

void VehicleController::onUpdate(float deltaSeconds)
{
    Vehicle* driven = vehicle();
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!driven || !scene || !m_inputEnabled) {
        return;
    }
    const Input& input = scene->services().input();
    const float wanted = std::clamp(input.actionValue(m_steerAction), -1.0f, 1.0f);
    // 0 - руль сразу там, куда просят.
    const float step = m_steerRate > 0.0f ? m_steerRate * deltaSeconds : kFullSteerSwing;
    m_steer += std::clamp(wanted - m_steer, -step, step);
    const float speed = driven->speed();
    const float fast = m_highSpeed > 0.0f ? std::min(std::abs(speed) / m_highSpeed, 1.0f) : 1.0f;
    const float steerScale = 1.0f + (m_highSpeedSteer - 1.0f) * fast;

    const VehiclePedals pedals = vehiclePedals(
        speed,
        std::clamp(input.actionValue(m_throttleAction), 0.0f, 1.0f),
        std::clamp(input.actionValue(m_brakeAction), 0.0f, 1.0f)
    );
    if (input.wasActionPressed(m_recoverAction)) {
        driven->recover();
    }
    const float handbrake = input.isActionDown(m_handbrakeAction) ? 1.0f : 0.0f;
    driven->setInput(pedals.throttle, pedals.brake, m_steer * steerScale, handbrake);
}

} // namespace yqlora
