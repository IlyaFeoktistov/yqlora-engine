#include "yqlora/terrain/TerrainTypes.hpp"

#include "yqlora/foliage/Foliage.hpp"
#include "yqlora/foliage/FoliageSystem.hpp"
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
    registry.registerSystem<FoliageSystem>();
    registry.registerComponent<Terrain>()
        .category(std::string(categories::kTerrain))
        .requiresNode<Node3D>()
        .property("data", &Terrain::data)
        .property("material", &Terrain::material)
        .resource(kinds::kMaterial, uses::kTerrainMaterial)
        .property("lodDistance", &Terrain::lodDistance)
        .min(kMinTerrainLodDistance)
        .property("lodError", &Terrain::lodError)
        .min(kMinTerrainLodError)
        .property("castShadows", &Terrain::castShadows);
    registry.registerComponent<TerrainCollider>().requiresComponent<Terrain>();
    // Растительность - часть ландшафта в меню, но стоит на любой поверхности.
    registry.registerComponent<Foliage>()
        .category(std::string(categories::kTerrain))
        .requiresNode<Node3D>()
        .property("data", &Foliage::data);
}

} // namespace yqlora
