#include "yqlora/gameplay/Checkpoint.hpp"

#include "yqlora/gameplay/Respawner.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

void Checkpoint::onStart()
{
    m_reached = false;
}

void Checkpoint::onEnable()
{
    m_watch.start(*this, [this](NodeRef other) {
        const Scene* scene = owner()->scene();
        Node* node = scene ? scene->find(other) : nullptr;
        auto* respawner = node ? node->getComponent<Respawner>() : nullptr;
        if (!respawner || (m_once && m_reached)) {
            return;
        }
        m_reached = true;
        respawner->setCheckpoint(NodeRef{owner()->id()});
        onReached.emit(other);
    });
}

void Checkpoint::onDisable()
{
    m_watch.stop();
}

} // namespace yqlora
