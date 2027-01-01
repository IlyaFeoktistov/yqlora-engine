#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/math/Math.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/Vehicle.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

#include <map>
#include <vector>

namespace JPH {

class PhysicsSystem;

} // namespace JPH

namespace yqlora {

class DebugLines;
class PhysicsBodies;
class Scene;

// Машины мира сцены (Vehicle) ограничениями транспорта Jolt. Создаются
// только в идущей сцене, после перестройки тел (sync перед шагом), и
// снимаются раньше, чем уходит их тело. Перед шагом - ввод, после -
// значения машины и колёс и положения узлов колёс.
class PhysicsVehicles {
public:
    PhysicsVehicles(Scene& scene, JPH::PhysicsSystem& system, PhysicsBodies& bodies);
    ~PhysicsVehicles();

    PhysicsVehicles(const PhysicsVehicles&) = delete;
    PhysicsVehicles& operator=(const PhysicsVehicles&) = delete;

    void changed(Vehicle& vehicle);
    void left(const Vehicle& vehicle);

    void sync();
    void beforeStep();
    void afterStep();
    // Узлы колёс - между двумя последними шагами; fraction - доля шага,
    // см. GameTime::fixedStepFraction.
    void interpolate(float fraction);

    std::size_t vehicleCount() const;
    void drawDebug(DebugLines& lines) const;

private:
    struct Wheel {
        VehicleWheel* component = nullptr;
        // Поворот узла колеса в осях тела при постройке и поворот модели
        // Jolt (ось X, верх Y) в том же положении: их разница держит
        // модель колеса так, как её поставили.
        Quat rest{1.0f, 0.0f, 0.0f, 0.0f};
        Quat joltRest{1.0f, 0.0f, 0.0f, 0.0f};
        // Масштаб узла колеса в мире: узел переставляется без него.
        Vec3 scale{1.0f};
        // Положение колеса в осях тела после двух последних шагов: между
        // ними узел колеса сглаживается каждый кадр, как тело.
        Pose previous;
        Pose current;
        bool sampled = false;
        bool grounded = false;
    };

    struct Entry {
        Vehicle* vehicle = nullptr;
        JPH::Ref<JPH::VehicleConstraint> constraint;
        JPH::Ref<JPH::VehicleCollisionTester> tester;
        JPH::BodyID body;
        std::vector<Wheel> wheels;
        VehicleKind kind = VehicleKind::Wheeled;
        bool dirty = true;
    };

    void bodyRemoved(JPH::BodyID id);
    void build(Entry& entry, JPH::BodyID body);
    void remove(Entry& entry);
    void sampleWheels(Entry& entry);

    Scene& m_scene;
    JPH::PhysicsSystem& m_system;
    PhysicsBodies& m_bodies;
    // По ID компонентов: построение и события идут в устойчивом порядке.
    std::map<ComponentId, Entry> m_vehicles;
    int m_bodyRemovedListener = 0;
};

} // namespace yqlora
