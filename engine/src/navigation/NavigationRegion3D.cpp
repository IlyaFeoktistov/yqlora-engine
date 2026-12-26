#include "yqlora/navigation/NavigationRegion3D.hpp"

#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

NavigationRegion3D::NavigationRegion3D(std::string name)
    : Node3D(std::move(name))
{
}

void NavigationRegion3D::onEnterScene()
{
    Node3D::onEnterScene();
    if (NavigationWorld* navigation = scene()->system<NavigationWorld>()) {
        navigation->add(*this);
    }
}

void NavigationRegion3D::onExitScene()
{
    if (NavigationWorld* navigation = scene()->system<NavigationWorld>()) {
        navigation->remove(*this);
    }
    Node3D::onExitScene();
}

} // namespace yqlora
