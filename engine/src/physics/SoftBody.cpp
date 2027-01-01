#include "yqlora/physics/SoftBody.hpp"

#include "yqlora/physics/PhysicsWorldAccess.hpp"

#include <algorithm>

namespace yqlora {

namespace {

float unit(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

} // namespace

void SoftBody::setStretchStiffness(float stiffness)
{
    m_stretchStiffness = unit(stiffness);
    changed();
}

void SoftBody::setBendStiffness(float stiffness)
{
    m_bendStiffness = unit(stiffness);
    changed();
}

void SoftBody::setDamping(float damping)
{
    m_damping = std::max(damping, 0.0f);
    tuned();
}

void SoftBody::setMaterial(Ref<PhysicsMaterialData> material)
{
    m_material = std::move(material);
    changed();
}

void SoftBody::setIterations(int iterations)
{
    m_iterations = std::clamp(iterations, kMinSoftBodyIterations, kMaxSoftBodyIterations);
    tuned();
}

void SoftBody::setDragCoefficient(float coefficient)
{
    m_dragCoefficient = std::max(coefficient, 0.0f);
}

void SoftBody::setLiftCoefficient(float coefficient)
{
    m_liftCoefficient = std::max(coefficient, 0.0f);
}

void SoftBody::setWindInfluence(float influence)
{
    m_windInfluence = std::max(influence, 0.0f);
}

void SoftBody::setReducedIterations(int iterations)
{
    m_reducedIterations = std::clamp(iterations, kMinSoftBodyIterations, kMaxSoftBodyIterations);
}

void SoftBody::setSimulateDistance(float distance)
{
    m_simulateDistance = std::max(distance, 0.0f);
}

void SoftBody::setReducedDistance(float distance)
{
    m_reducedDistance = std::max(distance, 0.0f);
}

void SoftBody::setMaxVertices(int vertices)
{
    m_maxVertices = std::max(vertices, 0);
}

void SoftBody::setCollisionLayers(LayerMask mask)
{
    m_collisionLayers = mask;
}

void SoftBody::setCollideWithCharacters(bool collide)
{
    m_collideWithCharacters = collide;
}

void SoftBody::changed()
{
    PhysicsWorldAccess::changed(*this);
}

void SoftBody::tuned()
{
    PhysicsWorldAccess::tuned(*this);
}

void SoftBody::onEnterScene()
{
    PhysicsWorldAccess::changed(*this);
}

void SoftBody::onExitScene()
{
    PhysicsWorldAccess::left(*this);
}

} // namespace yqlora
