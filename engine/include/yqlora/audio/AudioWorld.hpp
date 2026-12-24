#pragma once

#include "yqlora/scene/SceneSystem.hpp"

namespace yqlora {

// Звук сцены: её источники и слушатель (AU.3). Звучит только идущая игра -
// копия Play и собранная игра; редактируемая сцена молчит, даже если в
// ней есть источники.
class YQLORA_API AudioWorld final : public SceneSystem {
public:
    YQLORA_TYPE(AudioWorld, SceneSystem)

    explicit AudioWorld(Scene& scene);
    ~AudioWorld() override;

    // Сцена сейчас может звучать.
    bool audible() const;
};

} // namespace yqlora
