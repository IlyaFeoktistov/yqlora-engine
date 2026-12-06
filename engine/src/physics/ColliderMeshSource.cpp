#include "yqlora/physics/ColliderMeshSource.hpp"

#include "yqlora/physics/Collider.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node.hpp"

namespace yqlora {

namespace {

const MeshRenderer* rendererOf(const Collider& collider)
{
    return collider.owner() ? collider.owner()->getComponent<MeshRenderer>() : nullptr;
}

} // namespace

ResourceRef colliderMesh(const Collider& collider, ResourceRef own, MeshSource source)
{
    if (source == MeshSource::Mesh) {
        return own;
    }
    const MeshRenderer* renderer = rendererOf(collider);

    return renderer ? renderer->drawnMesh() : ResourceRef{};
}

std::string_view colliderMeshProblem(const Collider& collider, MeshSource source)
{
    if (source == MeshSource::Renderer && !rendererOf(collider)) {
        return "takes its mesh from the renderer, but the node has no MeshRenderer";
    }

    return {};
}

} // namespace yqlora
