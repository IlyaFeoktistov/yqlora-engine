#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

class PhysicsVehicles;
class VehicleWheel;

// Вид машины: на колёсах, мотоцикл (два колеса, держит равновесие и
// наклоняется в поворот) или на гусеницах (колёса слева и справа - две
// гусеницы, руль - разница их скоростей).
enum class VehicleKind : std::uint8_t {
    Wheeled,
    Motorcycle,
    Tracked,
};

// Как переключаются передачи: сами по оборотам или только из кода (shiftTo).
enum class VehicleGearbox : std::uint8_t {
    Auto,
    Manual,
};

// Колёса, которые стоят на одной оси (у них одна координата вдоль машины),
// - одна ось: дифференциал ведущей оси и стабилизатор между левым и правым.
// Колёса ближе этого вдоль машины считаются одной осью, м.
inline constexpr float kVehicleAxleTolerance = 0.1f;
// Руль не поворачивает колесо дальше поперёк машины, градусы.
inline constexpr float kMaxVehicleSteerAngle = 89.0f;
// Мотоцикл не наклоняется дальше, градусы.
inline constexpr float kMaxVehicleLeanAngle = 80.0f;
// Машина, наклонённая сильнее этого, градусы, лежит на боку или крыше:
// recover ставит её на колёса.
inline constexpr float kVehicleTippedAngle = 60.0f;
// На столько метров recover приподнимает машину, чтобы колёса встали на
// землю, а не в неё.
inline constexpr float kVehicleRecoverLift = 1.0f;

// Колёсная машина на теле своего узла (RigidBody, подвижное): двигатель с
// кривой момента, коробка передач, дифференциалы ведущих осей,
// стабилизаторы. Колёса - VehicleWheel на дочерних узлах; машина едет по
// оси узла вперёд (-Z), верх - +Y. Ввод (газ, тормоз, руль, ручник)
// задаётся кодом или готовым контроллером. Устройство -
// docs/architecture/vehicles.md.
class YQLORA_API Vehicle final : public Component {
public:
    YQLORA_TYPE(Vehicle, Component)

    Vehicle();

    VehicleKind kind() const
    {
        return m_kind;
    }

    void setKind(VehicleKind kind);

    // Наибольший наклон мотоцикла в повороте, градусы.
    float maxLeanAngle() const
    {
        return m_maxLeanAngle;
    }

    void setMaxLeanAngle(float degrees);

    // Наибольший момент двигателя, Н*м.
    float engineTorque() const
    {
        return m_engineTorque;
    }

    void setEngineTorque(float torque);

    // Доля наибольшего момента по оборотам: время кривой - обороты от
    // minRpm (0) до maxRpm (1), значение - доля от 0 до 1.
    const Curve& torqueCurve() const
    {
        return m_torqueCurve;
    }

    void setTorqueCurve(const Curve& curve);

    // Обороты холостого хода и отсечки, об/мин.
    float minRpm() const
    {
        return m_minRpm;
    }

    void setMinRpm(float rpm);

    float maxRpm() const
    {
        return m_maxRpm;
    }

    void setMaxRpm(float rpm);

    // Момент инерции двигателя, кг*м2: чем больше, тем медленнее он раскручивается.
    float engineInertia() const
    {
        return m_engineInertia;
    }

    void setEngineInertia(float inertia);

    VehicleGearbox gearbox() const
    {
        return m_gearbox;
    }

    void setGearbox(VehicleGearbox gearbox);

    // Передаточные числа передач вперёд, первая - первой; пустой список не
    // принимается.
    const std::vector<float>& gearRatios() const
    {
        return m_gearRatios;
    }

    void setGearRatios(const std::vector<float>& ratios);

    // Передаточное число задней передачи (меньше нуля).
    float reverseRatio() const
    {
        return m_reverseRatio;
    }

    void setReverseRatio(float ratio);

    // Время переключения, с: в нём момент до колёс не идёт.
    float shiftSeconds() const
    {
        return m_shiftSeconds;
    }

    void setShiftSeconds(float seconds);

    // Обороты, выше которых автомат переключается вверх и ниже которых - вниз.
    float shiftUpRpm() const
    {
        return m_shiftUpRpm;
    }

    void setShiftUpRpm(float rpm);

    float shiftDownRpm() const
    {
        return m_shiftDownRpm;
    }

    void setShiftDownRpm(float rpm);

    // Передаточное число главной передачи (между коробкой и колёсами).
    float differentialRatio() const
    {
        return m_differentialRatio;
    }

    void setDifferentialRatio(float ratio);

    // Во сколько раз одно колесо оси может крутиться быстрее другого, пока
    // момент не уходит к медленному (самоблокирующийся дифференциал); чем
    // ближе к 1, тем жёстче.
    float limitedSlipRatio() const
    {
        return m_limitedSlipRatio;
    }

    void setLimitedSlipRatio(float ratio);

    // Доля момента передней ведущей оси, когда ведущих осей несколько;
    // остальное делят задние поровну.
    float frontTorqueShare() const
    {
        return m_frontTorqueShare;
    }

    void setFrontTorqueShare(float share);

    // Жёсткость стабилизатора каждой оси с двумя колёсами, Н/м; 0 - без него.
    float antiRollStiffness() const
    {
        return m_antiRollStiffness;
    }

    void setAntiRollStiffness(float stiffness);

    // Ввод: газ от -1 (назад) до 1, тормоз и ручник от 0 до 1, руль от -1
    // (влево) до 1 (вправо). Держится, пока его не сменят.
    void setInput(float throttle, float brake, float steering, float handbrake);

    float throttle() const
    {
        return m_throttle;
    }

    float brake() const
    {
        return m_brake;
    }

    float steering() const
    {
        return m_steering;
    }

    float handbrake() const
    {
        return m_handbrake;
    }

    // После последнего шага: скорость вдоль машины, м/с (назад - меньше
    // нуля), обороты двигателя и передача (-1 задняя, 0 нейтраль, 1 первая).
    float speed() const
    {
        return m_speed;
    }

    float rpm() const
    {
        return m_rpm;
    }

    int gear() const
    {
        return m_gear;
    }

    // Включает передачу в коробке Manual (от -1 до числа передач).
    void shiftTo(int gear);

    // Лежит ли машина на боку или крыше (наклон больше kVehicleTippedAngle).
    bool isTipped() const;
    // Ставит перевёрнутую машину на колёса: курс тот же, поднята на
    // kVehicleRecoverLift, скорость погашена. Стоящую на колёсах не трогает;
    // false - нечего было делать.
    bool recover();

    // Колёса машины в порядке дерева; пока машина не построена - те, что
    // под узлом сейчас.
    std::vector<VehicleWheel*> wheels() const;
    // Для скриптов: число колёс и колесо по номеру в wheels(); за пределами -
    // пустая ссылка.
    int wheelCount() const;
    ComponentRef<VehicleWheel> wheel(int index) const;

    Event<int> onGearChanged;
    // Номер колеса в wheels() и есть ли теперь касание с землёй.
    Event<int, bool> onWheelContact;

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    friend class PhysicsVehicles;

    // Машину нужно построить заново.
    void changed();

    VehicleKind m_kind = VehicleKind::Wheeled;
    float m_maxLeanAngle = 45.0f;
    float m_engineTorque = 500.0f;
    Curve m_torqueCurve;
    float m_minRpm = 1000.0f;
    float m_maxRpm = 6000.0f;
    float m_engineInertia = 0.5f;
    VehicleGearbox m_gearbox = VehicleGearbox::Auto;
    std::vector<float> m_gearRatios{2.66f, 1.78f, 1.3f, 1.0f, 0.74f};
    float m_reverseRatio = -2.9f;
    float m_shiftSeconds = 0.5f;
    float m_shiftUpRpm = 4000.0f;
    float m_shiftDownRpm = 2000.0f;
    float m_differentialRatio = 3.42f;
    float m_limitedSlipRatio = 1.4f;
    float m_frontTorqueShare = 0.5f;
    float m_antiRollStiffness = 1000.0f;

    float m_throttle = 0.0f;
    float m_brake = 0.0f;
    float m_steering = 0.0f;
    float m_handbrake = 0.0f;
    // Передача, которую просил shiftTo, до следующего шага.
    int m_requestedGear = 0;
    bool m_shiftRequested = false;

    float m_speed = 0.0f;
    float m_rpm = 0.0f;
    int m_gear = 0;
};

// Колесо машины (Vehicle на узле выше): узел стоит там, где колесо, когда
// машина стоит на земле, и машина сама поворачивает, вращает и двигает его
// по подвеске, так что модель колеса под ним просто следует. Левое колесо -
// с отрицательным X в осях машины.
class YQLORA_API VehicleWheel final : public Component {
public:
    YQLORA_TYPE(VehicleWheel, Component)

    VehicleWheel();

    float radius() const
    {
        return m_radius;
    }

    void setRadius(float radius);

    float width() const
    {
        return m_width;
    }

    void setWidth(float width);

    // Полный ход подвески, м: колесо ходит вверх и вниз от места стоянки.
    float suspensionTravel() const
    {
        return m_suspensionTravel;
    }

    void setSuspensionTravel(float travel);

    // Жёсткость подвески частотой, Гц (1-2 у легковой), и затухание от 0 до 1.
    float suspensionFrequency() const
    {
        return m_suspensionFrequency;
    }

    void setSuspensionFrequency(float frequency);

    float suspensionDamping() const
    {
        return m_suspensionDamping;
    }

    void setSuspensionDamping(float damping);

    // Наибольший угол поворота руля, градусы; 0 - колесо не рулит.
    float maxSteerAngle() const
    {
        return m_maxSteerAngle;
    }

    void setMaxSteerAngle(float degrees);

    // Наибольший момент тормоза и ручника, Н*м; у ручника 0 - он это колесо
    // не держит.
    float maxBrakeTorque() const
    {
        return m_maxBrakeTorque;
    }

    void setMaxBrakeTorque(float torque);

    float maxHandbrakeTorque() const
    {
        return m_maxHandbrakeTorque;
    }

    void setMaxHandbrakeTorque(float torque);

    // Крутит ли двигатель это колесо.
    bool driven() const
    {
        return m_driven;
    }

    void setDriven(bool driven);

    // Сцепление шины вдоль и поперёк по проскальзыванию: время кривой -
    // проскальзывание (вдоль - доля скорости, поперёк - градусы), значение
    // - коэффициент трения.
    const Curve& longitudinalGrip() const
    {
        return m_longitudinalGrip;
    }

    void setLongitudinalGrip(const Curve& curve);

    const Curve& lateralGrip() const
    {
        return m_lateralGrip;
    }

    void setLateralGrip(const Curve& curve);

    // После последнего шага: стоит ли колесо на чём-то, проскальзывание
    // вдоль (доля скорости) и поперёк (градусы), длина подвески от точки
    // крепления, м, и угол поворота руля, градусы (вправо - плюс).
    bool isGrounded() const
    {
        return m_grounded;
    }

    float longitudinalSlip() const
    {
        return m_longitudinalSlip;
    }

    float lateralSlip() const
    {
        return m_lateralSlip;
    }

    float suspensionLength() const
    {
        return m_suspensionLength;
    }

    float steerAngle() const
    {
        return m_steerAngle;
    }

    // Точка касания в мире; без касания - под колесом на его радиусе.
    const Vec3& contactPoint() const
    {
        return m_contactPoint;
    }

    // Узел, на котором стоит колесо; пусто - в воздухе или на теле без узла.
    const NodeRef& contactNode() const
    {
        return m_contactNode;
    }

    // Физический материал под колесом; пусто - в воздухе или материал по
    // умолчанию.
    Ref<PhysicsMaterialData> surface() const
    {
        return m_surface;
    }

protected:
    void onEnterScene() override;
    void onExitScene() override;

private:
    friend class PhysicsVehicles;

    // Машина над колесом перестраивается.
    void changed();

    float m_radius = 0.35f;
    float m_width = 0.25f;
    float m_suspensionTravel = 0.3f;
    float m_suspensionFrequency = 1.5f;
    float m_suspensionDamping = 0.5f;
    float m_maxSteerAngle = 0.0f;
    float m_maxBrakeTorque = 1500.0f;
    float m_maxHandbrakeTorque = 0.0f;
    bool m_driven = false;
    Curve m_longitudinalGrip;
    Curve m_lateralGrip;

    bool m_grounded = false;
    float m_longitudinalSlip = 0.0f;
    float m_lateralSlip = 0.0f;
    float m_suspensionLength = 0.0f;
    float m_steerAngle = 0.0f;
    Vec3 m_contactPoint{0.0f};
    NodeRef m_contactNode;
    Ref<PhysicsMaterialData> m_surface;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::VehicleKind, "Wheeled", "Motorcycle", "Tracked")
YQLORA_ENUM_NAMES(yqlora::VehicleGearbox, "Auto", "Manual")
