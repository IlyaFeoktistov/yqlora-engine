#include "yqlora/gameplay/TriggerWatch.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/scene/Node.hpp"

#include <algorithm>

namespace yqlora {

void TriggerWatch::start(Component& owner, Listener onEnter)
{
    stop();
    for (Collider* collider : owner.owner()->getComponents<Collider>()) {
        if (!collider->isTrigger()) {
            continue;
        }
        m_connections.push_back(collider->onTriggerEnter.connect(owner, [this, onEnter](const NodeRef& other) {
            if (m_counts[other.id]++ == 0) {
                m_order.push_back(other);
                if (onEnter) {
                    onEnter(other);
                }
            }
        }));
        m_connections.push_back(collider->onTriggerExit.connect(owner, [this](const NodeRef& other) {
            const auto found = m_counts.find(other.id);
            if (found != m_counts.end() && --found->second <= 0) {
                m_counts.erase(found);
                std::erase(m_order, other);
            }
        }));
    }
    if (m_connections.empty()) {
        log::warn(
            "{} on node '{}' sees nobody: the node has no collider with isTrigger",
            owner.typeName(),
            owner.owner()->name()
        );
    }
}

void TriggerWatch::stop()
{
    m_connections.clear();
    m_counts.clear();
    m_order.clear();
}

std::vector<NodeRef> TriggerWatch::inside() const
{
    return m_order;
}

} // namespace yqlora
