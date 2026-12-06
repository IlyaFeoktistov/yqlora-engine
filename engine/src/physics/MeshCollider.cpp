#include "yqlora/physics/MeshCollider.hpp"

#include "yqlora/physics/ColliderMeshSource.hpp"

namespace yqlora {

void MeshCollider::setMesh(ResourceRef mesh)
{
    m_mesh = mesh;
    changed();
}

void MeshCollider::setSource(MeshSource source)
{
    m_source = source;
    changed();
}

ColliderShape MeshCollider::shape() const
{
    return MeshShape{.mesh = colliderMesh(*this, m_mesh, m_source).id, .convex = false};
}

std::string_view MeshCollider::shapeProblem() const
{
    return colliderMeshProblem(*this, m_source);
}

} // namespace yqlora
