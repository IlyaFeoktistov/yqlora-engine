#include "yqlora/ai/BehaviorAgent.hpp"

#include "yqlora/ai/BehaviorSystem.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

namespace {

BehaviorSystem* systemOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<BehaviorSystem>() : nullptr;
}

} // namespace

Blackboard& BehaviorAgent::blackboard()
{
    if (BehaviorSystem* system = systemOf(*this)) {
        system->prepare(*this);
    }

    return m_blackboard;
}

void BehaviorAgent::restart()
{
    // Узлы строятся заново: их состояние (какой ребёнок шёл) остаётся в покое.
    m_built = false;
    m_finished = false;
    m_time = 0.0;
    if (BehaviorSystem* system = systemOf(*this)) {
        system->prepare(*this);
    }
}

void BehaviorAgent::setPaused(bool paused)
{
    m_paused = paused;
}

void BehaviorAgent::onEnable()
{
    if (BehaviorSystem* system = systemOf(*this)) {
        system->add(*this);
    }
}

void BehaviorAgent::onDisable()
{
    if (BehaviorSystem* system = systemOf(*this)) {
        system->remove(*this);
    }
}

} // namespace yqlora
