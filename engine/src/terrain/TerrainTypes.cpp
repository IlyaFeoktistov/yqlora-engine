#include "yqlora/terrain/TerrainTypes.hpp"

#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainCollider.hpp"
#include "yqlora/terrain/TerrainSystem.hpp"

#include <string>

namespace yqlora {

void registerTerrainTypes(TypeRegistry& registry)
{
    registry.registerSystem<TerrainSystem>();
    registry.registerComponent<Terrain>()
        .category(std::string(categories::kTerrain))
        .requiresNode<Node3D>()
        .property("data", &Terrain::data)
        .property("material", &Terrain::material)
        .resource(kinds::kMaterial, uses::kTerrainMaterial)
        .property("lodDistance", &Terrain::lodDistance)
        .min(kMinTerrainLodDistance)
        .property("castShadows", &Terrain::castShadows);
    registry.registerComponent<TerrainCollider>().requiresComponent<Terrain>();
}

} // namespace yqlora
