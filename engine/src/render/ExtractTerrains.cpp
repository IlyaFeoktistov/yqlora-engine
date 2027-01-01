#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/Prepare.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainDetails.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"
#include "yqlora/terrain/TerrainSystem.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Мелочь ландшафта terrain на узле node: по элементу на подмеш каждой
// готовой ячейки с экземплярами.
void extractDetails(
    const Terrain& terrain,
    const Node3D& node,
    const TerrainSystem& terrains,
    FrameMaterials& materials,
    const Vec3& viewer,
    FrameData& frame
)
{
    const TerrainDetailCells* cells = terrains.detailCells(terrain, viewer);
    const TerrainData* data = terrain.terrainData();
    if (!cells || !data) {
        return;
    }
    ResourceCache& resources = terrain.owner()->scene()->services().resources();
    const Mat4 world = node.worldMatrix();
    for (const auto& [key, cell] : cells->cells()) {
        const TerrainDetail& kind = data->settings.details[static_cast<std::size_t>(key.kind)];
        const LoadedData<MeshData> mesh = resources.get<MeshData>(kind.mesh.id);
        if (!mesh || cell.instances.empty()) {
            continue;
        }
        // Границы мест экземпляров с запасом на самый большой меш вида.
        const Vec3 reach = glm::max(glm::abs(mesh.data->bounds.min), glm::abs(mesh.data->bounds.max))
                           * std::max(kind.width.y, kind.height.y);
        const float pad = glm::length(reach);
        const Bounds bounds = transformBounds({cell.bounds.min - pad, cell.bounds.max + pad}, world);
        const std::size_t material = materials.surface(kind.material.id);
        for (const SubMesh& submesh : mesh.data->submeshes) {
            frame.drawItems.push_back({
                .mesh = mesh.data,
                .meshId = kind.mesh.id,
                .meshRevision = mesh.revision,
                .firstIndex = submesh.firstIndex,
                .indexCount = submesh.indexCount,
                .world = world,
                .bounds = bounds,
                .material = material,
                .layer = node.layer(),
                .node = node.id(),
                .teleports = node.teleportsInHierarchy(),
                .castShadows = kind.castShadows,
                .receiveShadows = true,
                .instances = &cell.instances,
                .instancesId = cell.id,
                .instancesRevision = cell.revision,
                .fade = Vec2(kind.fadeStart, kind.fadeEnd),
            });
        }
    }
}

} // namespace

void extractTerrains(const Scene& scene, FrameMaterials& materials, const Vec3& viewer, FrameData& frame)
{
    const TerrainSystem* terrains = scene.system<TerrainSystem>();
    if (!terrains) {
        return;
    }
    ResourceCache& resources = scene.services().resources();
    for (const Terrain* terrain : terrains->terrains()) {
        const auto* node = dynamic_cast<const Node3D*>(terrain->owner());
        if (!node || !terrain->activeAndEnabled()) {
            continue;
        }
        const TerrainData* data = terrain->terrainData();
        if (!data) {
            continue;
        }
        TerrainDrawItem item{
            .data = data,
            .id = terrain->data.id,
            .revision = terrain->dataRevision(),
            .edits = &terrain->edits(),
            .editRevision = terrain->edits().revision(),
            .world = node->worldMatrix(),
            .material = materials.terrain(terrain->material.id),
            .lodDistance = std::max(terrain->lodDistance, kMinTerrainLodDistance),
            .lodError = std::max(terrain->lodError, kMinTerrainLodError),
            .castShadows = terrain->castShadows,
            .layer = node->layer(),
            .node = node->id(),
        };
        for (const Ref<TerrainLayerData>& reference : data->settings.layers) {
            FrameTerrainLayer layer{.id = reference.id, .tiling = kDefaultTerrainLayerTiling};
            const LoadedData<TerrainLayerData> loaded = resources.get<TerrainLayerData>(reference.id);
            if (loaded) {
                layer.revision = loaded.revision;
                layer.tiling = loaded.data->tiling;
                layer.triplanar = loaded.data->triplanar;
                layer.albedo = materials.texture(loaded.data->albedo.id, DefaultTexture::White);
                layer.normal = materials.texture(loaded.data->normal.id, DefaultTexture::Normal);
                layer.mask = materials.texture(loaded.data->mask.id, DefaultTexture::White);
            }
            item.layers.push_back(layer);
        }
        frame.terrains.push_back(std::move(item));
        extractDetails(*terrain, *node, *terrains, materials, viewer, frame);
    }
}

} // namespace yqlora
