#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/physics/LayerCollisionMatrix.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/BuiltinResources.hpp"

namespace yqlora {

class Collider;
class EngineServices;

// Земное ускорение свободного падения, м/с^2, вниз по Y.
inline constexpr float kEarthGravity = 9.81f;
inline constexpr Vec3 kDefaultGravity{0.0f, -kEarthGravity, 0.0f};
// Итерации решателя по скорости и по положению, как по умолчанию у Jolt:
// больше - устойчивее длинные цепи и стопки, но дороже.
inline constexpr int kDefaultVelocitySteps = 10;
inline constexpr int kDefaultPositionSteps = 2;
inline constexpr int kMinSolverSteps = 1;
inline constexpr int kMaxSolverSteps = 255;
// Плотность воздуха у земли при 15 градусах, кг/м^3: по ней ткань
// чувствует ветер и сопротивление воздуха.
inline constexpr float kDefaultAirDensity = 1.225f;
// Частиц тканей, которые симулируются в сцене разом, по умолчанию: около
// десятка флагов и плащей по несколько сотен частиц.
inline constexpr int kDefaultClothBudget = 8192;

// Раздел Physics настроек проекта: гравитация, итерации решателя, материал
// коллайдеров без своего и какие слои сталкиваются. Применяется сразу, в том числе во время Play: мир
// читает его перед каждым шагом.
class YQLORA_API PhysicsSettings final : public SettingsSection {
public:
    YQLORA_TYPE(PhysicsSettings, SettingsSection)

    const Vec3& gravity() const
    {
        return m_gravity;
    }

    void setGravity(const Vec3& gravity)
    {
        m_gravity = gravity;
    }

    int velocitySteps() const
    {
        return m_velocitySteps;
    }

    int positionSteps() const
    {
        return m_positionSteps;
    }

    // Прижимаются к [kMinSolverSteps, kMaxSolverSteps].
    void setVelocitySteps(int steps);
    void setPositionSteps(int steps);

    // Материал коллайдеров без своего; пусто - встроенный по умолчанию.
    Ref<PhysicsMaterialData> defaultMaterial() const
    {
        return m_defaultMaterial;
    }

    void setDefaultMaterial(Ref<PhysicsMaterialData> material)
    {
        m_defaultMaterial = material;
    }

    // Материал коллайдера с материалом material: свой или по умолчанию.
    ResourceId materialFor(Ref<PhysicsMaterialData> material) const;

    // Плотность воздуха, кг/м^3; не меньше 0.
    float airDensity() const
    {
        return m_airDensity;
    }

    void setAirDensity(float density);

    // Сколько частиц тканей симулируется в сцене разом; сверх него
    // замирают самые дальние от главной камеры ткани. Не меньше 0.
    int clothBudget() const
    {
        return m_clothBudget;
    }

    void setClothBudget(int particles);

    LayerCollisionMatrix& collisions()
    {
        return m_collisions;
    }

    const LayerCollisionMatrix& collisions() const
    {
        return m_collisions;
    }

private:
    Vec3 m_gravity = kDefaultGravity;
    int m_velocitySteps = kDefaultVelocitySteps;
    int m_positionSteps = kDefaultPositionSteps;
    Ref<PhysicsMaterialData> m_defaultMaterial{builtin::kDefaultPhysicsMaterial};
    LayerCollisionMatrix m_collisions;
    float m_airDensity = kDefaultAirDensity;
    int m_clothBudget = kDefaultClothBudget;
};

// Раздел Physics открытого проекта, а без проекта - значения по умолчанию.
YQLORA_API const PhysicsSettings& physicsSettingsOf(const EngineServices& services);

// Материал коллайдера, как его берут физика и акустика: свой материал
// коллайдера или материал по умолчанию раздела. nullptr - поверхность без
// коллайдера (звено цепи тел): материал по умолчанию.
YQLORA_API ResourceId colliderMaterial(const PhysicsSettings& settings, const Collider* collider);
// То же под точкой мира: у ландшафта - материал слоя под ней (шаги и удары
// по льду и по траве одного ландшафта звучат по-разному).
YQLORA_API ResourceId colliderMaterial(const PhysicsSettings& settings, const Collider* collider, const Vec3& point);

} // namespace yqlora
