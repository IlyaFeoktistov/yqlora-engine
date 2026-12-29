#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/MeshData.hpp"

#include <cstddef>

namespace yqlora {

struct CameraData;

// Полоса растворения уровней: вокруг порога screenSize на эту долю его в обе
// стороны рисуются оба соседних уровня, один растворяется в другом.
inline constexpr float kLodFadeBand = 0.1f;

// Какие уровни меша рисовать: level, а в полосе растворения ещё и next
// (следующий, грубее) с долей blend пикселей (0..1); blend 0 - только level.
struct LevelChoice {
    std::size_t level = 0;
    std::size_t next = 0;
    float blend = 0.0f;

    bool operator==(const LevelChoice&) const = default;
};

// Доля высоты кадра, которую занимает сфера вокруг границ bounds (в мире)
// для камеры camera; камера внутри сферы - 1 и больше.
YQLORA_API float screenShare(const Bounds& bounds, const CameraData& camera);

// Уровни меша для доли экрана share, сдвинутые на bias уровней (больше -
// грубее) и не дальше последнего.
YQLORA_API LevelChoice chooseLevels(const MeshData& mesh, float share, int bias);

} // namespace yqlora
