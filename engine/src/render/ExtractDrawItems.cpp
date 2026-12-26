#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/MeshSkin.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/shader/ShaderProfile.hpp"

namespace yqlora {

namespace {

// Матрицы костей меша node со скином skin в frame.skinMatrices и границы
// меша по ним; false - меш рисуется неподвижным (скина нет или он не годится).
// Вершина - выпуклая смесь своих костей, поэтому меш внутри объединения
// границ, перенесённых каждой костью: эти границы и отсекают его.
bool extractSkin(
    const Scene& scene,
    const Node3D& node,
    const MeshData& mesh,
    const MeshSkin* skin,
    FrameData& frame,
    std::uint32_t& offset,
    std::uint32_t& count,
    Bounds& bounds
)
{
    const SkinData* data = skin ? scene.services().resources().find<SkinData>(skin->skin.id) : nullptr;
    if (!data || mesh.skin.size() != mesh.vertices.size() || data->inverseBindMatrices.empty()) {
        return false;
    }
    const std::size_t bones = std::min(data->inverseBindMatrices.size(), kMaxSkinBones);
    const Mat4 toMesh = glm::inverse(node.worldMatrix());
    offset = static_cast<std::uint32_t>(frame.skinMatrices.size());
    count = static_cast<std::uint32_t>(bones);
    bool first = true;
    for (std::size_t i = 0; i < bones; ++i) {
        // Кость, которой нет в сцене, стоит в позе привязки: её матрица - единичная.
        const auto* bone = i < skin->bones.size() ? dynamic_cast<const Node3D*>(scene.find(skin->bones[i])) : nullptr;
        const Mat4 matrix = bone ? toMesh * bone->worldMatrix() * data->inverseBindMatrices[i] : Mat4(1.0f);
        frame.skinMatrices.push_back(matrix);
        const Bounds moved = transformBounds(mesh.bounds, node.worldMatrix() * matrix);
        bounds = first ? moved : Bounds{glm::min(bounds.min, moved.min), glm::max(bounds.max, moved.max)};
        first = false;
    }

    return true;
}

} // namespace

void extractDrawItems(const Scene& scene, FrameMaterials& materials, FrameData& frame)
{
    ResourceCache& resources = scene.services().resources();
    for (const MeshRenderer* renderer : scene.components<MeshRenderer>()) {
        if (!renderer->activeAndEnabled()) {
            continue;
        }
        const auto* node = dynamic_cast<const Node3D*>(renderer->owner());
        const ResourceId meshId = renderer->drawnMesh().id;
        const LoadedData<MeshData> mesh = resources.get<MeshData>(meshId);
        if (!node || !mesh) {
            continue;
        }
        Bounds bounds = transformBounds(mesh.data->bounds, node->worldMatrix());
        std::uint32_t skinOffset = 0;
        std::uint32_t skinCount = 0;
        if (!mesh.data->skin.empty()) {
            const auto* skin = node->getComponent<MeshSkin>();
            extractSkin(scene, *node, *mesh.data, skin, frame, skinOffset, skinCount, bounds);
        }
        for (std::size_t slot = 0; slot < mesh.data->submeshes.size(); ++slot) {
            const SubMesh& submesh = mesh.data->submeshes[slot];
            DrawItem item{
                .mesh = mesh.data,
                .meshId = meshId,
                .meshRevision = mesh.revision,
                .firstIndex = submesh.firstIndex,
                .indexCount = submesh.indexCount,
                .world = node->worldMatrix(),
                .bounds = bounds,
                .material = materials.surface(renderer->material(slot).id),
                .layer = node->layer(),
                .node = node->id(),
                .teleports = node->teleportsInHierarchy(),
                .castShadows = renderer->castShadows,
                .receiveShadows = renderer->receiveShadows,
                .skinOffset = skinOffset,
                .skinCount = skinCount,
            };
            if (const MaterialOverrides* overrides = renderer->findOverrides(slot)) {
                item.overrides = materials.addOverrides(item.material, *overrides);
            }
            frame.drawItems.push_back(item);
        }
    }
}

} // namespace yqlora
