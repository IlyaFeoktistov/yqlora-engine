#include "yqlora/foliage/FoliageSystem.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/SceneBranches.hpp"

namespace yqlora {

namespace {

// Меши ветки node с местом относительно корня (parent - место родителя).
void collectMeshes(const Node& node, const Mat4& parent, FoliageParts& parts)
{
    Mat4 local = parent;
    if (const auto* spatial = dynamic_cast<const Node3D*>(&node)) {
        local = parent * spatial->transform().matrix();
    }
    if (const auto* renderer = node.getComponent<MeshRenderer>(); renderer && renderer->drawnMesh().id != 0) {
        FoliageParts::Mesh mesh{
            .mesh = renderer->drawnMesh().id,
            .local = local,
            .castShadows = renderer->castShadows,
            .receiveShadows = renderer->receiveShadows,
        };
        for (const ResourceRef& material : renderer->materials()) {
            mesh.materials.push_back(material.id);
        }
        parts.meshes.push_back(std::move(mesh));
    }
    for (const auto& child : node.children()) {
        collectMeshes(*child, local, parts);
    }
}

} // namespace

FoliageSystem::FoliageSystem(Scene& scene)
    : SceneSystem(scene)
{
}

FoliageSystem::~FoliageSystem() = default;

const FoliageParts& FoliageSystem::parts(ResourceId prefab) const
{
    const EngineServices& services = scene().services();
    const void* source = services.resources().shareAny(prefab).data.get();
    FoliageParts& parts = m_parts[prefab];
    if (parts.source == source && source) {
        return parts;
    }
    parts = FoliageParts{.source = source};
    if (!source) {
        return parts;
    }
    // Корень экземпляра стоит в начале координат: его место - у экземпляра.
    if (const std::unique_ptr<Node>
            root = SceneBranches::instantiate(services.registry(), prefab, PrefabSources::of(services))) {
        collectMeshes(*root, Mat4(1.0f), parts);
        if (const auto* spatial = dynamic_cast<const Node3D*>(root.get())) {
            const Mat4 toRoot = glm::inverse(spatial->transform().matrix());
            for (FoliageParts::Mesh& mesh : parts.meshes) {
                mesh.local = toRoot * mesh.local;
            }
        }
    }

    return parts;
}

} // namespace yqlora
