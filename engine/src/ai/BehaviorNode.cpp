#include "yqlora/ai/BehaviorNode.hpp"

#include <algorithm>

namespace yqlora {

void BehaviorContext::claim(std::string_view resource)
{
    if (std::ranges::find(claimed, resource) == claimed.end()) {
        claimed.emplace_back(resource);
    }
}

void BehaviorContext::release(std::string_view resource, std::function<void()> action)
{
    released.emplace_back(std::string(resource), std::move(action));
}

void BehaviorContext::finishTick()
{
    for (auto& [resource, action] : released) {
        if (std::ranges::find(claimed, resource) == claimed.end() && action) {
            action();
        }
    }
    claimed.clear();
    released.clear();
}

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
