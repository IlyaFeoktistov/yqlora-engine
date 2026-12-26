#include "yqlora/ai/Perception.hpp"

#include "yqlora/ai/AiWorld.hpp"
#include "yqlora/ai/Perceivable.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

AiWorld* worldOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<AiWorld>() : nullptr;
}

} // namespace

void Perceivable::onEnable()
{
    if (AiWorld* world = worldOf(*this)) {
        world->add(*this);
    }
}

void Perceivable::onDisable()
{
    if (AiWorld* world = worldOf(*this)) {
        world->remove(*this);
    }
}

void Perception::onEnable()
{
    if (AiWorld* world = worldOf(*this)) {
        world->add(*this);
    }
}

void Perception::onDisable()
{
    if (AiWorld* world = worldOf(*this)) {
        world->remove(*this);
    }
}

const Perception::Memory* Perception::memoryOf(NodeRef target) const
{
    const auto found = std::ranges::find(m_memory, target, &Memory::node);

    return found != m_memory.end() ? &*found : nullptr;
}

std::vector<NodeRef> Perception::visibleTargets() const
{
    std::vector<NodeRef> result;
    for (const Memory& memory : m_memory) {
        if (memory.visible && memory.noticed) {
            result.push_back(memory.node);
        }
    }

    return result;
}

bool Perception::canSee(NodeRef target) const
{
    const Memory* memory = memoryOf(target);

    return memory && memory->visible && memory->noticed;
}

bool Perception::remembers(NodeRef target) const
{
    const Memory* memory = memoryOf(target);

    return memory && memory->noticed;
}

Vec3 Perception::lastKnownPosition(NodeRef target) const
{
    const Memory* memory = memoryOf(target);

    return memory && memory->noticed ? memory->lastPosition : Vec3(0.0f);
}

Attitude Perception::attitudeTo(NodeRef target) const
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    const Node* node = scene ? scene->find<Node>(target) : nullptr;
    const auto* perceivable = node ? node->getComponent<Perceivable>() : nullptr;
    if (!perceivable) {
        return Attitude::Neutral;
    }
    const AiWorld* world = worldOf(*this);

    return world ? world->attitude(faction, perceivable->faction) : Attitude::Neutral;
}

void Perception::forget(NodeRef target)
{
    std::erase_if(m_memory, [&](const Memory& memory) {
        return memory.node == target;
    });
}

} // namespace yqlora
