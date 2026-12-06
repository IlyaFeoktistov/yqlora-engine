#include "yqlora/gameplay/KillZone.hpp"

#include "yqlora/gameplay/Health.hpp"
#include "yqlora/gameplay/Respawner.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void KillZone::onEnable()
{
    m_watch.start(*this, [this](NodeRef other) {
        const Scene* scene = owner()->scene();
        Node* node = scene ? scene->find(other) : nullptr;
        if (!node) {
            return;
        }
        if (Health* health = node->getComponent<Health>()) {
            health->kill();
        } else if (auto* respawner = node->getComponent<Respawner>()) {
            respawner->respawn();
        }
    });
}

void KillZone::onDisable()
{
    m_watch.stop();
}

} // namespace yqlora
