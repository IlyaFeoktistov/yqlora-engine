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
// грубее) и не дальше последнего. С impostorScreenSize > 0 за последним
// уровнем меша идёт ещё один - импостер (impostorLevel), с этим порогом.
YQLORA_API LevelChoice chooseLevels(const MeshData& mesh, float share, int bias, float impostorScreenSize = 0.0f);

// Номер уровня импостера у меша: за всеми уровнями самого меша.
inline std::size_t impostorLevel(const MeshData& mesh)
{
    return mesh.lods.size() + 1;
}

} // namespace yqlora
