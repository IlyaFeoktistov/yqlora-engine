#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <cstdint>

namespace yqlora {

// Как громкость падает с расстоянием между minDistance и maxDistance.
enum class AudioRolloff : std::uint8_t {
    // Как в жизни: вдвое дальше - вдвое тише, после maxDistance не падает.
    Inverse,
    // Ровно до нуля на maxDistance: за ним звука нет.
    Linear,
    // Быстрее обратного: звук держится у источника и быстро гаснет.
    Exponential,
    // По своей кривой rolloffCurve: время - расстояние в метрах, значение -
    // доля громкости.
    Custom,
};

// Скорость звука в воздухе, м/с: от неё допплер.
inline constexpr float kSpeedOfSound = 343.0f;
inline constexpr float kDefaultMinDistance = 1.0f;
inline constexpr float kDefaultMaxDistance = 50.0f;
// Радиус источника для лучей стен, м: край мягко уходит за угол.
inline constexpr float kDefaultOcclusionRadius = 0.5f;
// Полный круг, градусы: конус без направления.
inline constexpr float kFullConeAngle = 360.0f;

// Как звук ведёт себя в пространстве: у источника на узле и у разового звука.
struct SpatialSound {
    // 0 - плоский звук (музыка, интерфейс), 1 - звук в мире, между - смесь.
    float spatial = 1.0f;
    // Ближе minDistance громкость полная, дальше maxDistance не падает
    // (Linear - звука нет).
    float minDistance = kDefaultMinDistance;
    float maxDistance = kDefaultMaxDistance;
    AudioRolloff rolloff = AudioRolloff::Inverse;
    // Сила допплера: 0 - нет, 1 - как в жизни.
    float dopplerFactor = 1.0f;
    // Конус вокруг взгляда узла (-Z), полные углы в градусах: внутри inner
    // громкость полная, снаружи outer - coneOuterVolume, между - переход.
    float coneInnerAngle = kFullConeAngle;
    float coneOuterAngle = kFullConeAngle;
    float coneOuterVolume = 0.0f;
    // Кривая затухания у Custom.
    Curve rolloffCurve;
    // Воздух гасит высокие частоты с расстоянием (три полосы): дальний
    // выстрел - глухой удар.
    bool airAbsorption = true;
    // Звук приходит с задержкой по скорости звука: гром, дальний взрыв.
    bool speedOfSoundDelay = false;
    // Стены между источником и слушателем глушат звук по своему материалу.
    bool occlusion = true;
    float occlusionRadius = kDefaultOcclusionRadius;
    // Доля звука в отзвук помещения вокруг слушателя, 0..1.
    float reverbSend = 1.0f;

    bool operator==(const SpatialSound&) const = default;
};

// sound в допустимых пределах: spatial и coneOuterVolume - 0..1, расстояния
// и допплер - не меньше 0, maxDistance - не меньше minDistance, углы - 0..360.
YQLORA_API SpatialSound clamped(const SpatialSound& sound);

// Быстрее этого, м/с, за кадр не движутся, а перескакивают (возрождение,
// телепорт, смена уровня): допплера на скачке нет.
inline constexpr float kMaxDopplerSpeed = 100.0f;

// Скорость звучащего или слышащего, который за deltaSeconds прошёл из from
// в to, для допплера; ноль при deltaSeconds 0 и на скачке.
YQLORA_API Vec3 soundVelocity(const Vec3& from, const Vec3& to, float deltaSeconds);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AudioRolloff, "Inverse", "Linear", "Exponential", "Custom")
