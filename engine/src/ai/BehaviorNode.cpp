#include "yqlora/ai/BehaviorNode.hpp"

namespace yqlora {

BehaviorStatus BehaviorNode::run(BehaviorContext& context)
{
    if (!m_running) {
        onStart(context);
    }
    m_last = tick(context);
    m_running = m_last == BehaviorStatus::Running;
    m_ticked = true;

    return m_last;
}

void BehaviorNode::abort(BehaviorContext& context)
{
    if (!m_running) {
        return;
    }
    for (const auto& child : m_children) {
        child->abort(context);
    }
    onAbort(context);
    m_running = false;
}

void BehaviorNode::frame(BehaviorContext& context)
{
    if (!m_running) {
        return;
    }
    onFrame(context);
    for (const auto& child : m_children) {
        child->frame(context);
    }
}

const BehaviorNode* BehaviorNode::runningLeaf() const
{
    if (!m_running) {
        return nullptr;
    }
    for (const auto& child : m_children) {
        if (const BehaviorNode* leaf = child->runningLeaf()) {
            return leaf;
        }
    }

    return this;
}

} // namespace yqlora
