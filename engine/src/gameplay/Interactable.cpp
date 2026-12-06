#include "yqlora/gameplay/Interactable.hpp"

#include <algorithm>

namespace yqlora {

void Interactable::setHoldTime(float seconds)
{
    m_holdTime = std::max(seconds, 0.0f);
}

void Interactable::interact(NodeRef interactor)
{
    if (!activeAndEnabled()) {
        return;
    }
    onInteract.emit(interactor);
}

void Interactable::setFocused(bool focused)
{
    if (focused == m_focused) {
        return;
    }
    m_focused = focused;
    if (!focused) {
        setHoldProgress(0.0f);
    }
    if (focused) {
        onFocused.emit();
    } else {
        onUnfocused.emit();
    }
}

void Interactable::setHoldProgress(float progress)
{
    progress = std::clamp(progress, 0.0f, 1.0f);
    if (progress == m_holdProgress) {
        return;
    }
    m_holdProgress = progress;
    onHoldProgress.emit(progress);
}

void Interactable::onDisable()
{
    setFocused(false);
}

} // namespace yqlora
