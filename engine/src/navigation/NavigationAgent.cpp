#include "yqlora/navigation/NavigationAgent.hpp"

#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>

namespace yqlora {

namespace {

NavigationWorld* worldOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<NavigationWorld>() : nullptr;
}

} // namespace

bool NavigationAgent::setDestination(const Vec3& destination)
{
    NavigationWorld* world = worldOf(*this);

    return world && world->setDestination(*this, destination);
}

void NavigationAgent::stop()
{
    if (NavigationWorld* world = worldOf(*this)) {
        world->stop(*this);
    } else {
        m_moving = false;
    }
}

std::vector<Vec3> NavigationAgent::path() const
{
    NavigationWorld* world = worldOf(*this);
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!m_moving || !world || !node) {
        return {};
    }

    return world->findPath(node->worldPosition(), m_destination, areaCosts);
}

float NavigationAgent::remainingDistance() const
{
    const std::vector<Vec3> corners = path();
    float length = 0.0f;
    for (std::size_t i = 1; i < corners.size(); ++i) {
        length += glm::length(corners[i] - corners[i - 1]);
    }

    return length;
}

void NavigationAgent::onEnable()
{
    if (NavigationWorld* world = worldOf(*this)) {
        world->add(*this);
    }
}

void NavigationAgent::onDisable()
{
    if (NavigationWorld* world = worldOf(*this)) {
        world->remove(*this);
    }
}

} // namespace yqlora
