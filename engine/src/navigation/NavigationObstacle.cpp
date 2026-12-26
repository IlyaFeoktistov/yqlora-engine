#include "yqlora/navigation/NavigationObstacle.hpp"

#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void NavigationObstacle::onEnable()
{
    Scene* scene = owner()->scene();
    if (NavigationWorld* world = scene ? scene->system<NavigationWorld>() : nullptr) {
        world->add(*this);
    }
}

void NavigationObstacle::onDisable()
{
    Scene* scene = owner()->scene();
    if (NavigationWorld* world = scene ? scene->system<NavigationWorld>() : nullptr) {
        world->remove(*this);
    }
}

} // namespace yqlora
