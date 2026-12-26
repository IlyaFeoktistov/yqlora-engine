#include "yqlora/navigation/NavigationTypes.hpp"

#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

namespace yqlora {

namespace {

constexpr float kMinNavigationSize = 0.01f;
constexpr float kMinTileCells = 8.0f;
constexpr float kMaxTileCells = 256.0f;

} // namespace

void registerNavigationTypes(TypeRegistry& registry)
{
    registry.registerSystem<NavigationWorld>();
    registry.registerNode<NavigationRegion3D>()
        .property("agentRadius", &NavigationRegion3D::agentRadius)
        .min(kMinNavigationSize)
        .property("agentHeight", &NavigationRegion3D::agentHeight)
        .min(kMinNavigationSize)
        .property("maxSlope", &NavigationRegion3D::maxSlope, PropertyHint::Angle)
        .range(0.0f, kMaxCharacterSlope)
        .property("stepHeight", &NavigationRegion3D::stepHeight)
        .min(0.0f)
        .property("cellSize", &NavigationRegion3D::cellSize)
        .min(kMinNavigationSize)
        .property("cellHeight", &NavigationRegion3D::cellHeight)
        .min(kMinNavigationSize)
        .property("tileCells", &NavigationRegion3D::tileCells)
        .range(kMinTileCells, kMaxTileCells)
        .property("layers", &NavigationRegion3D::layers, PropertyHint::Layers)
        .property("map", &NavigationRegion3D::map);
}

} // namespace yqlora
