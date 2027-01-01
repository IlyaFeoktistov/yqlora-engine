// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

// Частицы ткани из кода: часть Cloth, которой нужен мир Jolt.

#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/PhysicsWorldImpl.hpp"

namespace yqlora {

void Cloth::addImpulse(const Vec3& position, const Vec3& impulse, float radius)
{
    if (PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this)) {
        cloths->addImpulse(*this, position, impulse, radius);
    }
}

void Cloth::teleport()
{
    if (PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this)) {
        cloths->teleport(*this);
    }
}

bool Cloth::frozen() const
{
    const PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this);

    return !cloths || cloths->frozen(*this);
}

int Cloth::activeIterations() const
{
    const PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this);

    return cloths ? cloths->activeIterations(*this) : 0;
}

int Cloth::vertexCount() const
{
    const PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this);

    return cloths ? cloths->vertexCount(*this) : 0;
}

Vec3 Cloth::vertexPosition(int vertex) const
{
    const PhysicsCloths* cloths = PhysicsWorldJolt::clothsOf(*this);

    return cloths ? cloths->vertexPosition(*this, vertex) : Vec3(0.0f);
}

} // namespace yqlora
