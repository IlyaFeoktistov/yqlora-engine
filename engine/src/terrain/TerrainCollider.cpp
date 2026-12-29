#include "yqlora/terrain/TerrainCollider.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainConstants.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"

namespace yqlora {

ColliderShape TerrainCollider::shape() const
{
    return HeightFieldShape{};
}

std::string_view TerrainCollider::shapeProblem() const
{
    const Terrain* terrain = owner() ? owner()->getComponent<Terrain>() : nullptr;
    if (!terrain) {
        return "has no Terrain on its node";
    }
    if (!terrain->terrainData()) {
        return "has a Terrain without terrain data";
    }

    return {};
}

int terrainLayerAt(const Collider* collider, const Vec3& point)
{
    const auto* field = dynamic_cast<const TerrainCollider*>(collider);
    const Terrain* terrain = field && field->owner() ? field->owner()->getComponent<Terrain>() : nullptr;

    return terrain ? terrain->layerAt(point.x, point.z) : kNoTerrainLayer;
}

Ref<PhysicsMaterialData> surfaceMaterialAt(const Collider& collider, const Vec3& point)
{
    const int layer = terrainLayerAt(&collider, point);
    if (layer == kNoTerrainLayer) {
        return collider.material();
    }
    // terrainLayerAt дал слой - значит, есть и ландшафт с данными в сцене.
    const Node* node = collider.owner();
    const TerrainData* data = node->getComponent<Terrain>()->terrainData();

    return terrainLayerMaterial(
        node->scene()->services().resources(),
        data->settings.layers[static_cast<std::size_t>(layer)],
        collider
    );
}

Ref<PhysicsMaterialData> terrainLayerMaterial(
    ResourceCache& resources,
    const Ref<TerrainLayerData>& layer,
    const Collider& collider
)
{
    const LoadedData<TerrainLayerData> loaded = resources.get<TerrainLayerData>(layer.id);

    return loaded && loaded.data->physicsMaterial.id != 0 ? loaded.data->physicsMaterial : collider.material();
}

} // namespace yqlora
