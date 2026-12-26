#include "yqlora/navigation/NavigationTypes.hpp"

#include "yqlora/navigation/NavigationAgent.hpp"
#include "yqlora/navigation/NavigationLink3D.hpp"
#include "yqlora/navigation/NavigationObstacle.hpp"
#include "yqlora/navigation/NavigationRegion3D.hpp"
#include "yqlora/navigation/NavigationSettings.hpp"
#include "yqlora/navigation/NavigationSurface.hpp"
#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

namespace {

constexpr float kMinNavigationSize = 0.01f;
constexpr float kMinTileCells = 8.0f;
constexpr float kMaxTileCells = 256.0f;

} // namespace

void registerNavigationTypes(TypeRegistry& registry)
{
    registry.registerSettings<NavigationSettings>("navigation")
        .property("areas", &NavigationSettings::areas, &NavigationSettings::setAreas);
    registry.registerSystem<NavigationWorld>();
    registry.registerComponent<NavigationSurface>()
        .category(std::string(categories::kNavigation))
        .guide(std::string(guides::kNavigation))
        .property("area", &NavigationSurface::area, PropertyHint::NavigationAreaName);
    registry.registerNode<NavigationRegion3D>()
        .guide(std::string(guides::kNavigation))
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
    registry.registerNode<NavigationLink3D>()
        .guide(std::string(guides::kNavigation))
        .property("end", &NavigationLink3D::end)
        .property("bidirectional", &NavigationLink3D::bidirectional)
        .property("radius", &NavigationLink3D::radius)
        .min(kMinNavigationSize)
        .property("kind", &NavigationLink3D::kind)
        .property("speed", &NavigationLink3D::speed)
        .min(kMinNavigationSize)
        .property("jumpHeight", &NavigationLink3D::jumpHeight)
        .min(0.0f)
        .property("area", &NavigationLink3D::area, PropertyHint::NavigationAreaName);
    registry.registerComponent<NavigationObstacle>()
        .category(std::string(categories::kNavigation))
        .guide(std::string(guides::kNavigation))
        .requiresNode<Node3D>()
        .property("size", &NavigationObstacle::size);
    registry.registerComponent<NavigationAgent>()
        .category(std::string(categories::kNavigation))
        .guide(std::string(guides::kNavigation))
        .requiresNode<Node3D>()
        .property("speed", &NavigationAgent::speed)
        .min(0.0f)
        .property("acceleration", &NavigationAgent::acceleration)
        .min(0.0f)
        .property("turnSpeed", &NavigationAgent::turnSpeed)
        .min(0.0f)
        .property("faceMovement", &NavigationAgent::faceMovement)
        .property("radius", &NavigationAgent::radius)
        .min(kMinNavigationSize)
        .property("height", &NavigationAgent::height)
        .min(kMinNavigationSize)
        .property("stoppingDistance", &NavigationAgent::stoppingDistance)
        .min(0.0f)
        .property("areaCosts", &NavigationAgent::areaCosts)
        .event("onArrived", &NavigationAgent::onArrived)
        .event("onNoPath", &NavigationAgent::onNoPath)
        .event("onStuck", &NavigationAgent::onStuck)
        .method("setDestination", &NavigationAgent::setDestination, {{"destination"}})
        .method("stop", &NavigationAgent::stop)
        .method("isMoving", &NavigationAgent::isMoving)
        .method("isStuck", &NavigationAgent::isStuck)
        .method("remainingDistance", &NavigationAgent::remainingDistance);
}

} // namespace yqlora
