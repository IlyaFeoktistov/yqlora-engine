#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Component.hpp"

#include <string>

namespace yqlora {

class Vehicle;

// Ниже этой скорости, м/с, тормоз включает задний ход, а газ на заднем ходу
// - передний: машина почти стоит.
inline constexpr float kVehicleStopSpeed = 1.0f;

// Газ и тормоз машины по педалям: на ходу вперёд газ разгоняет, тормоз
// тормозит; почти стоя тормоз включает задний ход; на заднем ходу педали
// меняются ролями. Значения - для Vehicle::setInput.
struct VehiclePedals {
    float throttle = 0.0f;
    float brake = 0.0f;
};

// speed - скорость машины вдоль неё (назад - меньше нуля), throttle и
// brake - педали от 0 до 1.
YQLORA_API VehiclePedals vehiclePedals(float speed, float throttle, float brake);

// Готовое управление машиной (Vehicle на том же узле) с действий ввода:
// газ, тормоз (он же задний ход), руль, ручник, переворот на колёса. Руль доходит до упора за
// 1 / steerRate секунды и слабеет с ростом скорости до highSpeedSteer на
// highSpeed, так что на скорости машину не разворачивает от касания
// клавиши. Действия - из группы Vehicle; контекст ввода машины пускает их,
// пока игрок за рулём.
class YQLORA_API VehicleController final : public Component {
public:
    YQLORA_TYPE(VehicleController, Component)

    // Выключенный не читает ввод и отпускает педали и руль.
    bool inputEnabled() const
    {
        return m_inputEnabled;
    }

    void setInputEnabled(bool enabled);

    // Доля полного поворота руля за секунду.
    float steerRate() const
    {
        return m_steerRate;
    }

    void setSteerRate(float rate);

    // Скорость, м/с, на которой руль поворачивает колёса только на
    // highSpeedSteer от полного.
    float highSpeed() const
    {
        return m_highSpeed;
    }

    void setHighSpeed(float speed);

    float highSpeedSteer() const
    {
        return m_highSpeedSteer;
    }

    void setHighSpeedSteer(float share);

    const std::string& throttleAction() const
    {
        return m_throttleAction;
    }

    void setThrottleAction(const std::string& action)
    {
        m_throttleAction = action;
    }

    const std::string& brakeAction() const
    {
        return m_brakeAction;
    }

    void setBrakeAction(const std::string& action)
    {
        m_brakeAction = action;
    }

    const std::string& steerAction() const
    {
        return m_steerAction;
    }

    void setSteerAction(const std::string& action)
    {
        m_steerAction = action;
    }

    // Поставить перевёрнутую машину на колёса (Vehicle::recover).
    const std::string& recoverAction() const
    {
        return m_recoverAction;
    }

    void setRecoverAction(const std::string& action)
    {
        m_recoverAction = action;
    }

    const std::string& handbrakeAction() const
    {
        return m_handbrakeAction;
    }

    void setHandbrakeAction(const std::string& action)
    {
        m_handbrakeAction = action;
    }

protected:
    void onUpdate(float deltaSeconds) override;

private:
    Vehicle* vehicle() const;

    bool m_inputEnabled = true;
    float m_steerRate = 4.0f;
    float m_highSpeed = 30.0f;
    float m_highSpeedSteer = 0.35f;
    std::string m_throttleAction = "Throttle";
    std::string m_brakeAction = "Brake";
    std::string m_steerAction = "Steer";
    std::string m_handbrakeAction = "Handbrake";
    std::string m_recoverAction = "Recover";
    // Руль сейчас, от -1 до 1: догоняет ввод со скоростью steerRate.
    float m_steer = 0.0f;
};

} // namespace yqlora
