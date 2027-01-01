#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace yqlora {

// Уровень ткани по бюджету скорости: полные итерации, урезанные, замерла.
enum class ClothLevel : std::uint8_t {
    Full,
    Reduced,
    Frozen,
};

// Доля границы дальности, на которую её сдвигает нынешний уровень: дальше
// уходят за border * (1 + доля), ближе возвращаются до border * (1 - доля),
// поэтому ткань на границе не переключается каждый кадр.
inline constexpr float kClothDistanceHysteresis = 0.1f;

// Уровень ткани на расстоянии distance от главной камеры, если сейчас она
// на уровне current.
YQLORA_API ClothLevel clothLevelAt(ClothLevel current, float distance, float simulateDistance, float reducedDistance);

// Ткань, которая просит места в бюджете сцены.
struct ClothDemand {
    int particles = 0;
    float distance = 0.0f;
};

// Какие ткани замирают сверх бюджета budget частиц: места достаются по
// близости к камере, поэтому замирают самые дальние. Ответ - по порядку
// demands.
YQLORA_API std::vector<bool> clothBudgetFreezes(std::span<const ClothDemand> demands, int budget);

// Самое широкое соотношение сторон экрана, которое учитывает проверка
// "вне экрана": физика не знает окна, поэтому берёт конус, в который
// влезает кадр 21:9, и видимую ткань невидимой не считает никогда.
inline constexpr float kWidestScreenAspect = 21.0f / 9.0f;

// Попадает ли шар (center, radius) в конус обзора камеры в eye, которая
// смотрит вдоль forward (единичный) с вертикальным углом fovDegrees.
YQLORA_API bool insideViewCone(
    const Vec3& eye,
    const Vec3& forward,
    float fovDegrees,
    const Vec3& center,
    float radius
);

} // namespace yqlora
