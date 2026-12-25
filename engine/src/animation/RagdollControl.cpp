// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

// Части Ragdoll и RagdollSystem, которым нужен мир Jolt.

#include "yqlora/animation/Ragdoll.hpp"
#include "yqlora/physics/PhysicsWorldImpl.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void Ragdoll::addImpulse(int index, const Vec3& impulse, const Vec3& point)
{
    if (PhysicsRagdolls* ragdolls = PhysicsWorldJolt::ragdollsOf(*this)) {
        ragdolls->addImpulse(*this, index, impulse, point);
    }
}

Vec3 Ragdoll::partPosition(int index) const
{
    const PhysicsRagdolls* ragdolls = PhysicsWorldJolt::ragdollsOf(*this);

    return ragdolls ? ragdolls->partPosition(*this, index) : Vec3(0.0f);
}

Vec3 Ragdoll::partVelocity(int index) const
{
    const PhysicsRagdolls* ragdolls = PhysicsWorldJolt::ragdollsOf(*this);

    return ragdolls ? ragdolls->partVelocity(*this, index) : Vec3(0.0f);
}

void RagdollSystem::update(float /*deltaSeconds*/)
{
    if (PhysicsRagdolls* ragdolls = PhysicsWorldJolt::ragdollsOf(scene())) {
        ragdolls->follow(scene().time().fixedStepFraction());
    }
}

} // namespace yqlora
