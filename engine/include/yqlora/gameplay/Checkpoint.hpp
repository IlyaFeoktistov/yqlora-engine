#pragma once

#include "yqlora/gameplay/TriggerWatch.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

namespace yqlora {

// Контрольная точка: узел с Respawner, вошедший в триггеры этого узла,
// возрождается здесь (в положении и повороте этого узла).
class YQLORA_API Checkpoint final : public Component {
public:
    YQLORA_TYPE(Checkpoint, Component)

    // Срабатывает только в первый раз.
    bool once() const
    {
        return m_once;
    }

    void setOnce(bool once)
    {
        m_once = once;
    }

    bool isReached() const
    {
        return m_reached;
    }

    // Кто дошёл.
    Event<NodeRef> onReached;

protected:
    void onStart() override;
    void onEnable() override;
    void onDisable() override;

private:
    bool m_once = false;
    bool m_reached = false;
    TriggerWatch m_watch;
};

} // namespace yqlora
