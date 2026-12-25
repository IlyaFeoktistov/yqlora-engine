#pragma once

#include "yqlora/audio/AcousticScene.hpp"
#include "yqlora/audio/ReverbProbeData.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <atomic>
#include <functional>
#include <optional>

namespace yqlora {

class Acoustics;

// Где ставить пробы: коробка (единичный куб 0..1, перенесённый матрицей
// volume в мир), шаг сетки и высота над полом, метры.
struct ReverbBakeVolume {
    Mat4 volume{1.0f};
    float spacing = 0.0f;
    float height = 0.0f;
};

// Запекает отзвук сцены scene в пробы внутри volume: пробы встают сеткой на
// пол (Steam Audio ищет его лучами вниз) на высоте ушей, отклик в каждой
// считается теми же лучами и отражениями, что и на ходу. Долгое: зовётся из
// рабочего потока, progress (0..1) - из него же; cancel, поднятый из любого
// потока, обрывает запекание. nullopt - Steam Audio не готов, пробы не
// встали (нет пола в коробке) или запекание оборвали.
YQLORA_API std::optional<ReverbProbeData> bakeReverbProbes(
    const Acoustics& acoustics,
    const AcousticSceneData& scene,
    const ReverbBakeVolume& volume,
    const std::atomic<bool>& cancel,
    const std::function<void(float)>& progress = {}
);

} // namespace yqlora
