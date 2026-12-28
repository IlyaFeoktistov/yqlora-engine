#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/FrameMaterials.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainEditing.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"
#include "yqlora/terrain/TerrainSystem.hpp"

#include <algorithm>

namespace yqlora {

void extractTerrains(const Scene& scene, FrameMaterials& materials, FrameData& frame)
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
    }
}

} // namespace yqlora
