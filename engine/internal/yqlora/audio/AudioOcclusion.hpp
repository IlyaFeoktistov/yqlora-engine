#pragma once

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"

namespace yqlora {

class Scene;

// Лучей на один расчёт пути звука: в центр источника и по кругу его радиуса.
inline constexpr int kOcclusionRays = 9;

// Сколько прямого звука доходит до слушателя: доля незакрытых лучей
// (1 - открыто, 0 - закрыто целиком) и что пропускают стены по полосам.
struct AcousticPath {
    float occlusion = 1.0f;
    AcousticBands transmission{1.0f, 1.0f, 1.0f};

    bool operator==(const AcousticPath&) const = default;
};

struct OcclusionQuery {
    Vec3 source{0.0f};
    Vec3 listener{0.0f};
    // Радиус источника: лучи по его краю дают мягкий переход за углом.
    float radius = 0.0f;
    LayerMask layers = kAllLayers;
    // Тела этих узлов и их предков звук не закрывают: источник на ящике,
    // слушатель в голове персонажа, и ещё один узел слушателя (тело игрока
    // при камере от третьего лица).
    NodeId sourceNode = 0;
    NodeId listenerNode = 0;
    NodeId listenerIgnore = 0;
};

// Путь звука по физическому миру сцены scene (kOcclusionRays лучей).
// Пропускание - произведение пропускания стен на центральном луче (или на
// первом закрытом луче края, если центр открыт) по их физическим
// материалам. Без физического мира - открыто.
YQLORA_API AcousticPath traceAcousticPath(Scene& scene, const OcclusionQuery& query);

} // namespace yqlora
