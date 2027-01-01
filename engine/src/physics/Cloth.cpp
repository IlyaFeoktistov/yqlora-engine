#include "yqlora/physics/Cloth.hpp"

#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/scene/Node.hpp"

#include <algorithm>
#include <cstddef>

namespace yqlora {

namespace {

float unit(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

// Убирает вершину из всех групп якорей; пустые группы уходят.
void dropFromAnchors(std::vector<ClothAnchor>& anchors, int vertex)
{
    for (ClothAnchor& anchor : anchors) {
        std::erase(anchor.vertices, vertex);
    }
    std::erase_if(anchors, [](const ClothAnchor& anchor) {
        return anchor.vertices.empty();
    });
}

} // namespace

void Cloth::setStretchStiffness(float stiffness)
{
    m_stretchStiffness = unit(stiffness);
    changed();
}

void Cloth::setShearStiffness(float stiffness)
{
    m_shearStiffness = unit(stiffness);
    changed();
}

void Cloth::setBendStiffness(float stiffness)
{
    m_bendStiffness = unit(stiffness);
    changed();
}

void Cloth::setMassPerArea(float mass)
{
    m_mass = std::max(mass, kMinClothMass);
    changed();
}

void Cloth::setDamping(float damping)
{
    m_damping = std::max(damping, 0.0f);
    tuned();
}

void Cloth::setMaterial(Ref<PhysicsMaterialData> material)
{
    m_material = std::move(material);
    changed();
}

void Cloth::setThickness(float thickness)
{
    m_thickness = std::max(thickness, 0.0f);
    tuned();
}

void Cloth::setPinDistance(float distance)
{
    m_pinDistance = std::max(distance, 0.0f);
    changed();
}

void Cloth::setIterations(int iterations)
{
    m_iterations = std::clamp(iterations, kMinClothIterations, kMaxClothIterations);
    tuned();
}

void Cloth::setDragCoefficient(float coefficient)
{
    m_dragCoefficient = std::max(coefficient, 0.0f);
}

void Cloth::setLiftCoefficient(float coefficient)
{
    m_liftCoefficient = std::max(coefficient, 0.0f);
}

void Cloth::setWindInfluence(float influence)
{
    m_windInfluence = std::max(influence, 0.0f);
}

void Cloth::setReducedIterations(int iterations)
{
    m_reducedIterations = std::clamp(iterations, kMinClothIterations, kMaxClothIterations);
}

void Cloth::setSimulateDistance(float distance)
{
    m_simulateDistance = std::max(distance, 0.0f);
}

void Cloth::setReducedDistance(float distance)
{
    m_reducedDistance = std::max(distance, 0.0f);
}

void Cloth::setMaxVertices(int vertices)
{
    m_maxVertices = std::max(vertices, 0);
}

void Cloth::setCollisionLayers(LayerMask mask)
{
    m_collisionLayers = mask;
}

void Cloth::setCollideWithCharacters(bool collide)
{
    m_collideWithCharacters = collide;
}

void Cloth::setPinWeights(std::vector<float> weights)
{
    for (float& weight : weights) {
        weight = unit(weight);
    }
    m_pinWeights = std::move(weights);
    changed();
}

float Cloth::pinWeight(int vertex) const
{
    if (vertex < 0 || vertex >= static_cast<int>(m_pinWeights.size())) {
        return kFreeWeight;
    }

    return m_pinWeights[static_cast<std::size_t>(vertex)];
}

void Cloth::setPinWeight(int vertex, float weight)
{
    if (vertex < 0) {
        return;
    }
    const auto index = static_cast<std::size_t>(vertex);
    if (index >= m_pinWeights.size()) {
        m_pinWeights.resize(index + 1, kFreeWeight);
    }
    m_pinWeights[index] = unit(weight);
    changed();
}

void Cloth::setAnchors(std::vector<ClothAnchor> anchors)
{
    m_anchors = std::move(anchors);
    changed();
}

void Cloth::pin(int vertex, const NodeRef& node)
{
    if (vertex < 0) {
        return;
    }
    dropFromAnchors(m_anchors, vertex);
    const bool own = node.id == 0 || (owner() && node.id == owner()->id());
    if (!own) {
        const auto group = std::ranges::find(m_anchors, node, &ClothAnchor::node);
        if (group != m_anchors.end()) {
            group->vertices.push_back(vertex);
        } else {
            m_anchors.push_back({node, {vertex}});
        }
    }
    setPinWeight(vertex, kPinnedWeight);
}

void Cloth::unpin(int vertex)
{
    dropFromAnchors(m_anchors, vertex);
    setPinWeight(vertex, kFreeWeight);
}

void Cloth::changed()
{
    PhysicsWorldAccess::changed(*this);
}

void Cloth::tuned()
{
    PhysicsWorldAccess::tuned(*this);
}

void Cloth::onEnterScene()
{
    PhysicsWorldAccess::changed(*this);
}

void Cloth::onExitScene()
{
    PhysicsWorldAccess::left(*this);
}

} // namespace yqlora
