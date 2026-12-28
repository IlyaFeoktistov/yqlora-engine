#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Layers.hpp"

namespace yqlora {

inline constexpr float kDefaultDecalAngleFade = 0.3f;

// Картинка, спроецированная на поверхности внутри коробки узла: след пули,
// грязь, подпалина, разметка, плакат. Проецирует вдоль -Z узла; ложится в
// поверхность до освещения, поэтому свет, тени и отражения видят её частью
// поверхности. Что декаль рисует и какие каналы поверхности меняет (цвет,
// нормаль, шероховатость, металличность, свечение) - её материал с
// шейдером декали (decal.glsl).
class YQLORA_API Decal final : public Component {
public:
    YQLORA_TYPE(Decal, Component)

    // Коробка проекции с серединой в узле, метры: x и y - картинка, z -
    // глубина, на которую она проникает.
    Vec3 size{1.0f, 1.0f, 1.0f};
    Ref<MaterialAsset> material{};
    float opacity = 1.0f;
    // Поверхность, отвёрнутая от проекции, гасит декаль, чтобы она не
    // тянулась по боку стены: декаль в полную силу, пока косинус угла между
    // проекцией и поверхностью не меньше angleFade, и гаснет к 90 градусам.
    // 0 - не гаснет совсем (ложится и на обратную сторону).
    float angleFade = kDefaultDecalAngleFade;
    // Больше - выше других декалей на той же поверхности и важнее, когда
    // декалей больше, чем берёт кадр.
    int priority = 0;
    // Слои объектов, на которые декаль ложится (например, не на персонажей).
    LayerMask layers = kAllLayers;

protected:
    void onEnterScene() override;
    void onExitScene() override;
};

} // namespace yqlora
