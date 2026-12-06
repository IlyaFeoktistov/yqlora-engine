#include "yqlora/gameplay/DamageZone.hpp"

#include "yqlora/gameplay/Health.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

void DamageZone::setDamageOnEnter(float amount)
{
    m_damageOnEnter = std::max(amount, 0.0f);
}

void DamageZone::setDamagePerSecond(float amount)
{
    m_damagePerSecond = std::max(amount, 0.0f);
}

Health* DamageZone::healthOf(NodeRef node) const
{
    const Scene* scene = owner()->scene();
    Node* found = scene ? scene->find(node) : nullptr;
    if (!found || !inMask(m_layers, found->layer())) {
        return nullptr;
    }

    return found->getComponent<Health>();
}

void DamageZone::onEnable()
{
    m_watch.start(*this, [this](NodeRef other) {
        if (Health* health = healthOf(other)) {
            health->damage(m_damageOnEnter, NodeRef{owner()->id()});
        }
    });
}

void DamageZone::onDisable()
{
    m_watch.stop();
    m_pending.clear();
}

void DamageZone::onUpdate(float deltaSeconds)
{
    const std::vector<NodeRef> inside = m_watch.inside();
    std::erase_if(m_pending, [&](const auto& entry) {
        return std::ranges::find(inside, NodeRef{entry.first}) == inside.end();
    });
    if (m_damagePerSecond <= 0.0f) {
        return;
    }
    for (const NodeRef& other : inside) {
        Health* health = healthOf(other);
        if (!health) {
            continue;
        }
        float& pending = m_pending[other.id];
        // Мёртвому не копится: вернувшись к жизни в зоне, он не получит всё сразу.
        if (health->isDead()) {
            pending = 0.0f;
            continue;
        }
        pending += m_damagePerSecond * deltaSeconds;
        if (health->damage(pending, NodeRef{owner()->id()})) {
            pending = 0.0f;
        }
    }
}

} // namespace yqlora
