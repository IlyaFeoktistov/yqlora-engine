#pragma once

#include "yqlora/gameplay/TriggerWatch.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

// Смерть всем, кто вошёл в триггеры своего узла: пропасть под уровнем,
// дробилка. У кого нет Health, но есть Respawner, сразу возрождается.
class YQLORA_API KillZone final : public Component {
public:
    YQLORA_TYPE(KillZone, Component)

protected:
    void onEnable() override;
    void onDisable() override;

private:
    TriggerWatch m_watch;
};

} // namespace yqlora
