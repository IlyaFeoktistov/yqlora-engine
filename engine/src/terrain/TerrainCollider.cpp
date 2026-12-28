#include "yqlora/terrain/TerrainCollider.hpp"

#include "yqlora/scene/Node.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainConstants.hpp"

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

} // namespace yqlora
