#pragma once

#include "yqlora/gameplay/TriggerWatch.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"

#include <map>

namespace yqlora {

class Health;

inline constexpr float kDefaultDamageOnEnter = 10.0f;

// Урон тем, у кого Health, в триггерах своего узла: шипы, лава, огонь.
// Урон в секунду копится по времени и доходит, как только Health его
// принимает, поэтому за время в зоне отнимается damagePerSecond на секунду
// при любой частоте кадров и любой неуязвимости.
class YQLORA_API DamageZone final : public Component {
public:
    YQLORA_TYPE(DamageZone, Component)

    // Урон один раз при входе.
    float damageOnEnter() const
    {
        return m_damageOnEnter;
    }

    void setDamageOnEnter(float amount);

    // Урон в секунду, пока внутри.
    float damagePerSecond() const
    {
        return m_damagePerSecond;
    }

    void setDamagePerSecond(float amount);

    // Слои узлов, которым зона наносит урон.
    LayerMask layers() const
    {
        return m_layers;
    }

    void setLayers(LayerMask layers)
    {
        m_layers = layers;
    }

protected:
    void onEnable() override;
    void onDisable() override;
    void onUpdate(float deltaSeconds) override;

private:
    Health* healthOf(NodeRef node) const;

    float m_damageOnEnter = kDefaultDamageOnEnter;
    float m_damagePerSecond = 0.0f;
    LayerMask m_layers = kAllLayers;
    TriggerWatch m_watch;
    // Урон в секунду, который Health ещё не принял.
    std::map<NodeId, float> m_pending;
};

} // namespace yqlora
