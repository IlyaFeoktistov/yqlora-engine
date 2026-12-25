#pragma once

#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {

// Кто слышит: положение, куда у него право (единичный) и скорость, м/с.
struct AudioEar {
    Vec3 position{0.0f};
    Vec3 right{1.0f, 0.0f, 0.0f};
    Vec3 velocity{0.0f};
};

// Откуда звучит: положение, взгляд (для конуса) и скорость, м/с.
struct AudioEmitter {
    Vec3 position{0.0f};
    Vec3 forward{0.0f, 0.0f, -1.0f};
    Vec3 velocity{0.0f};
};

// Что пространство делает со звуком в этот кадр: множитель громкости,
// панорама (-1 слева, 1 справа) и множитель высоты (допплер).
struct SpatialMix {
    float gain = 1.0f;
    float pan = 0.0f;
    float pitch = 1.0f;
};

// Множитель громкости на расстоянии distance.
YQLORA_API float rolloffGain(AudioRolloff rolloff, float distance, float minDistance, float maxDistance);

// Звук emitter для ear по настройкам sound; spatial смешивает с плоским
// звуком (множители 1, панорама 0) по прямой.
YQLORA_API SpatialMix spatialize(const SpatialSound& sound, const AudioEmitter& emitter, const AudioEar& ear);

} // namespace yqlora
