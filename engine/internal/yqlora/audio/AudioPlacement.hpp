#pragma once

#include "yqlora/audio/AudioOcclusion.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/core/Export.hpp"

namespace yqlora {

class Acoustics;
class AudioVoice;

// Слушатель этого кадра для всех звуков сцены: где он, HRTF ли (наушники)
// и Steam Audio, по которому считается воздух.
struct AudioListenerFrame {
    AudioEar ear;
    bool binaural = true;
    const Acoustics* acoustics = nullptr;
};

// Ставит голосу громкость, высоту и пространство звука emitter для
// слушателя frame: громкость volume и высота pitch - свои у звука,
// расстояние, конус, допплер, направление, воздух и задержка - от sound,
// стены - path.
YQLORA_API void placeVoice(
    AudioVoice& voice,
    const SpatialSound& sound,
    const AudioEmitter& emitter,
    float volume,
    float pitch,
    const AudioListenerFrame& frame,
    const AcousticPath& path = {}
);

} // namespace yqlora
