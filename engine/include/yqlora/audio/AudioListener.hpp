#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"

namespace yqlora {

// Уши игры на узле, обычно на главной камере: звук слышен оттуда и с этим
// поворотом. Слушает первый включённый; без него - главная камера сцены.
class YQLORA_API AudioListener final : public Component {
public:
    YQLORA_TYPE(AudioListener, Component)

    // Ещё один узел, чьи тела не закрывают звук от слушателя: тело игрока,
    // когда камера с ушами висит за ним. Тела узла слушателя и его предков
    // не закрывают звук и так.
    NodeRef ignore;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
