#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <string>
#include <vector>

namespace yqlora {

// Фон места на узле: ветер в поле, ручей, сверчки ночью. Пока слушатель в
// форме зоны, по кругу играет её клип, плоско, без направления и отзвука
// (фон записан уже со своим местом); снаружи он гаснет по краю формы. Зоны
// с большим priority закрывают меньшие: входя в дом из леса, слушатель
// слышит, как лес уходит, а дом приходит. Звучит, как и всё, только идущая
// игра; голосом зоны владеет AudioWorld.
class YQLORA_API AmbientZone final : public Component {
public:
    YQLORA_TYPE(AmbientZone, Component)

    ZoneShape shape;
    Ref<AudioClipAsset> clip;
    // 0..1.
    float volume = 1.0f;
    std::string bus = std::string(kEffectsBus);
    int priority = 0;
    // 0..1: игра плавно включает зону, меняя его.
    float weight = 1.0f;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

// Зона фона в точке слушателя: её вес там (форма на weight) и приоритет.
struct AmbientZoneSample {
    int priority = 0;
    float weight = 0.0f;
};

// Доли громкости зон в точке, в том же порядке: зоны идут от большего
// priority к меньшему; зона берёт свой вес из того, что не закрыли старшие,
// зоны одного приоритета звучат вместе и закрывают младших по самой
// весомой из них.
YQLORA_API std::vector<float> blendAmbientZones(const std::vector<AmbientZoneSample>& zones);

} // namespace yqlora
