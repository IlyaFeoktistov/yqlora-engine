#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"

#include <string>

namespace yqlora {

inline constexpr Vec3 kDefaultPerceivableAim{0.0f, 1.0f, 0.0f};

// То, что персонажи с Perception могут увидеть: игрок, приманка, морковка.
// Восприятие смотрит только на такие узлы, а не на все узлы сцены.
class YQLORA_API Perceivable final : public Component {
public:
    YQLORA_TYPE(Perceivable, Component)

    std::string faction;
    // Куда смотрят лучи зрения, в осях узла: грудь человека, а не его ступни.
    Vec3 aimOffset = kDefaultPerceivableAim;

protected:
    void onEnable() override;
    void onDisable() override;
};

} // namespace yqlora
