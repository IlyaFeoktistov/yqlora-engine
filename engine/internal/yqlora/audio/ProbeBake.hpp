#pragma once

#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Layers.hpp"

#include <atomic>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace yqlora {

class Acoustics;
class PhysicsWorld;

// Где ставить пробы: коробка (единичный куб с центром в нуле, -0.5..0.5,
// перенесённый матрицей volume в мир; так считает Steam Audio, хотя в его
// описании сказано 0..1), шаг сетки и высота над полом, метры.
struct ProbeBakeVolume {
    Mat4 volume{1.0f};
    float spacing = 0.0f;
    float height = 0.0f;
};

// Проба: центр на высоте ушей и шар, в котором она слышна.
struct ProbePoint {
    Vec3 center{0.0f};
    float radius = 0.0f;
};

// Пробы сеткой на полу коробки (Steam Audio ищет пол лучами вниз сцены
// scene) на высоте ушей. Быстро; пусто - Steam Audio не готов или пола нет.
YQLORA_API std::vector<ProbePoint> placeProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    const ProbeBakeVolume& volume
);

// Убрать пробы внутри коллайдеров слоёв layers: Steam Audio ставит их и в
// толщу стен, а такая проба видит обе стороны стены и тянет звук сквозь
// неё. Главный поток: запрос к физике.
YQLORA_API void dropProbesInside(std::vector<ProbePoint>& probes, PhysicsWorld& physics, LayerMask layers);

// Запекает звук сцены scene в пробы probes: первый слой - отзвук в каждой,
// теми же лучами и отражениями, что и на ходу, второй - пути между
// пробами, которые видят друг друга (по ним звук обходит препятствия). Ход:
// отзвук - первая половина, пути - вторая. Долгое: зовётся из рабочего
// потока, progress (0..1) - из него же; cancel, поднятый из любого потока,
// обрывает запекание. nullopt - Steam Audio не готов, проб нет или
// запекание оборвали.
YQLORA_API std::optional<AcousticProbeData> bakeAcousticProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    std::span<const ProbePoint> probes,
    const std::atomic<bool>& cancel,
    const std::function<void(float)>& progress = {}
);

} // namespace yqlora
