#include "yqlora/physics/PhysicsSettings.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/terrain/TerrainCollider.hpp"

#include <algorithm>

namespace yqlora {

void PhysicsSettings::setVelocitySteps(int steps)
{
    m_velocitySteps = std::clamp(steps, kMinSolverSteps, kMaxSolverSteps);
}

void PhysicsSettings::setAirDensity(float density)
{
    m_airDensity = std::max(density, 0.0f);
}

void PhysicsSettings::setClothBudget(int particles)
{
    m_clothBudget = std::max(particles, 0);
}

void PhysicsSettings::setPositionSteps(int steps)
{
    m_positionSteps = std::clamp(steps, kMinSolverSteps, kMaxSolverSteps);
}

ResourceId PhysicsSettings::materialFor(Ref<PhysicsMaterialData> material) const
{
    if (material.id != 0) {
        return material.id;
    }

    return m_defaultMaterial.id != 0 ? m_defaultMaterial.id : builtin::kDefaultPhysicsMaterial;
}

const PhysicsSettings& physicsSettingsOf(const EngineServices& services)
{
    static const PhysicsSettings defaults;
    const Project* project = services.project();
    const SettingsSection* section = project ? project->settings().find(typeNameOf<PhysicsSettings>()) : nullptr;

    return section ? static_cast<const PhysicsSettings&>(*section) : defaults;
}

ResourceId colliderMaterial(const PhysicsSettings& settings, const Collider* collider)
{
    return settings.materialFor(collider ? collider->material() : Ref<PhysicsMaterialData>{});
}

ResourceId colliderMaterial(const PhysicsSettings& settings, const Collider* collider, const Vec3& point)
{
    return settings.materialFor(collider ? surfaceMaterialAt(*collider, point) : Ref<PhysicsMaterialData>{});
}

} // namespace yqlora
