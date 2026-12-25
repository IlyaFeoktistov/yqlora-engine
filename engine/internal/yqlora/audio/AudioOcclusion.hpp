#pragma once

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Layers.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <array>
#include <cstddef>

namespace yqlora {

class Scene;

// Лучей на один расчёт пути звука: в центр источника и по кругу его радиуса.
inline constexpr int kOcclusionRays = 9;

// Амбисоника первого порядка направлений обхода: четыре коэффициента.
inline constexpr std::size_t kAroundChannels = 4;

// Звук, обошедший препятствия по запечённым пробам (через дверь, за угол):
// сколько его доходит по полосам и откуда он приходит (сферические
// гармоники в осях мира). found == false - обхода нет, только прямой звук.
struct AroundPath {
    bool found = false;
    AcousticBands eq{0.0f, 0.0f, 0.0f};
    std::array<float, kAroundChannels> directions{};

    bool operator==(const AroundPath&) const = default;
};

// Сколько прямого звука доходит до слушателя: доля незакрытых лучей
// (1 - открыто, 0 - закрыто целиком) и что пропускают стены по полосам; и
// звук, обошедший препятствия.
struct AcousticPath {
    float occlusion = 1.0f;
    AcousticBands transmission{1.0f, 1.0f, 1.0f};
    AroundPath around;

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
