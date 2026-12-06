#include "yqlora/physics/ConvexCollider.hpp"

#include "yqlora/physics/ColliderMeshSource.hpp"

namespace yqlora {

void ConvexCollider::setMesh(ResourceRef mesh)
{
    m_mesh = mesh;
    changed();
}

void ConvexCollider::setSource(MeshSource source)
{
    m_source = source;
    changed();
}

ColliderShape ConvexCollider::shape() const
{
    return MeshShape{.mesh = colliderMesh(*this, m_mesh, m_source).id, .convex = true};
}

std::string_view ConvexCollider::shapeProblem() const
{
    return colliderMeshProblem(*this, m_source);
}

} // namespace yqlora
