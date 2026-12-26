#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/PostProcess.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/ZoneShape.hpp"

namespace yqlora {

// Объём постобработки на узле: камера в его форме получает его заменённые
// поля, снаружи они гаснут по краю формы (blendDistance). Объёмы с большим
// priority ложатся поверх меньших, каждый по своему весу.
class YQLORA_API PostProcessVolume final : public Component {
public:
    YQLORA_TYPE(PostProcessVolume, Component)

    ZoneShape shape;
    int priority = 0;
    // 0..1: игра плавно включает объём, меняя его (удар, сон, мало здоровья).
    float weight = 1.0f;
    PostProcessSettings settings;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
