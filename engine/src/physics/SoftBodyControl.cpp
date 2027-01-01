// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

// Частицы мягкого тела из кода: часть SoftBody, которой нужен мир Jolt.

#include "yqlora/physics/PhysicsWorldImpl.hpp"
#include "yqlora/physics/SoftBody.hpp"

namespace yqlora {

void SoftBody::addImpulse(const Vec3& position, const Vec3& impulse, float radius)
{
    if (PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this)) {
        softBodies->addImpulse(*this, position, impulse, radius);
    }
}

void SoftBody::teleport()
{
    if (PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this)) {
        softBodies->teleport(*this);
    }
}

bool SoftBody::frozen() const
{
    const PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this);

    return !softBodies || softBodies->frozen(*this);
}

int SoftBody::activeIterations() const
{
    const PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this);

    return softBodies ? softBodies->activeIterations(*this) : 0;
}

int SoftBody::vertexCount() const
{
    const PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this);

    return softBodies ? softBodies->vertexCount(*this) : 0;
}

Vec3 SoftBody::vertexPosition(int vertex) const
{
    const PhysicsSoftBodies* softBodies = PhysicsWorldJolt::softBodiesOf(*this);

    return softBodies ? softBodies->vertexPosition(*this, vertex) : Vec3(0.0f);
}

} // namespace yqlora
