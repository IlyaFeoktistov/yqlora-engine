#include "yqlora/gameplay/Pickup.hpp"

#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

void Pickup::setAmount(int amount)
{
    m_amount = std::max(amount, 0);
}

void Pickup::onStart()
{
    m_picked = false;
}

void Pickup::onEnable()
{
    m_watch.start(*this, [this](NodeRef other) {
        Scene* scene = owner()->scene();
        const Node* picker = scene ? scene->find(other) : nullptr;
        if (m_picked || !picker || (!m_pickerGroup.empty() && !picker->isInGroup(m_pickerGroup))) {
            return;
        }
        m_picked = true;
        onPicked.emit(other, m_item, m_amount);
        if (m_destroyOnPick) {
            scene->destroy(*owner());
        }
    });
}

void Pickup::onDisable()
{
    m_watch.stop();
}

} // namespace yqlora
