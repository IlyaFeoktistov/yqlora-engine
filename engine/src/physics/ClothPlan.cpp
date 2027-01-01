#include "yqlora/physics/SoftBodyPlan.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/ClothBindingCache.hpp"
#include "yqlora/physics/ClothMesh.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <memory>

namespace yqlora {

namespace {

const MeshRenderer* rendererOf(const Cloth& cloth)
{
    const Node* node = cloth.owner();
    const auto* renderer = node ? node->getComponent<MeshRenderer>() : nullptr;

    return renderer && renderer->activeAndEnabled() ? renderer : nullptr;
}

ResourceCache* resourcesOf(const Cloth& cloth)
{
    const Scene* scene = cloth.owner() ? cloth.owner()->scene() : nullptr;

    return scene ? &scene->services().resources() : nullptr;
}

} // namespace

std::vector<SoftSource> clothSources(const Cloth& cloth)
{
    const MeshRenderer* renderer = rendererOf(cloth);
    ResourceCache* resources = resourcesOf(cloth);
    if (!renderer || !resources) {
        return {};
    }
    std::vector<SoftSource> sources;
    for (const ResourceId id : {renderer->mesh().id, cloth.simMesh().id}) {
        const LoadedData<MeshData> data = resources->get<MeshData>(id);
        sources.push_back({id, data ? data.revision : 0});
    }

    return sources;
}

std::optional<SoftBodyPlan> planCloth(const Cloth& cloth, ClothBindingCache& bindings)
{
    const auto* node = dynamic_cast<const Node3D*>(cloth.owner());
    const MeshRenderer* renderer = rendererOf(cloth);
    ResourceCache* resources = resourcesOf(cloth);
    if (!node || !renderer || !resources) {
        return std::nullopt;
    }
    const LoadedData<MeshData> render = resources->get<MeshData>(renderer->mesh().id);
    const bool separate = cloth.simMesh().id != 0;
    const LoadedData<MeshData> sim = separate ? resources->get<MeshData>(cloth.simMesh().id) : render;
    if (!render || !sim || render.data->vertices.empty() || sim.data->vertices.empty()) {
        return std::nullopt;
    }

    auto mesh = std::make_shared<const ClothMesh>(weldClothMesh(*sim.data));
    SoftBodyPlan plan;
    const Mat4& nodeWorld = node->worldMatrix();
    for (const Vec3& point : mesh->positions) {
        plan.rest.push_back(Vec3(nodeWorld * Vec4(point, 1.0f)));
    }
    plan.masses = clothParticleMasses(*mesh, plan.rest, cloth.massPerArea());
    plan.faces = mesh->triangles;
    plan.stretchCompliance = softCompliance(cloth.stretchStiffness());
    plan.shearCompliance = optionalSoftCompliance(cloth.shearStiffness());
    plan.bendCompliance = optionalSoftCompliance(cloth.bendStiffness());
    plan.lraMultiplier = softLraMultiplier(cloth.stretchStiffness());
    plan.vertexRadius = cloth.thickness();
    // Ткань видна с обеих сторон: луч попадает в неё с любой.
    plan.doubleSided = true;

    // Суставы: узел ткани и узлы якорей.
    const Scene& scene = *node->scene();
    plan.joints = {node->id()};
    const std::size_t count = mesh->positions.size();
    std::vector<std::uint32_t> jointOf(count, 0);
    for (const ClothAnchor& anchor : cloth.anchors()) {
        if (anchor.node.id == node->id() || !dynamic_cast<const Node3D*>(scene.find(anchor.node.id))) {
            continue;
        }
        const auto joint = static_cast<std::uint32_t>(plan.joints.size());
        plan.joints.push_back(anchor.node.id);
        for (const int vertex : anchor.vertices) {
            if (vertex >= 0 && static_cast<std::size_t>(vertex) < count) {
                jointOf[static_cast<std::size_t>(vertex)] = joint;
            }
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        const float weight = cloth.pinWeight(static_cast<int>(i));
        if (weight < kFreeWeight) {
            plan.pins.push_back({static_cast<std::uint32_t>(i), jointOf[i], weight * cloth.pinDistance()});
        }
    }

    plan.drawn = *render.data;
    if (separate) {
        const std::shared_ptr<const ClothBinding> binding = bindings.binding(
            {renderer->mesh().id, render.revision},
            *render.data,
            {cloth.simMesh().id, sim.revision},
            *mesh
        );
        plan.pose = [mesh, binding](std::span<const Vec3> local, MeshData& drawn) {
            poseBoundVertices(*mesh, *binding, local, drawn);
        };
    } else {
        plan.pose = [mesh](std::span<const Vec3> local, MeshData& drawn) {
            poseClothVertices(*mesh, local, drawn);
        };
    }
    plan.sources = clothSources(cloth);

    return plan;
}

} // namespace yqlora
