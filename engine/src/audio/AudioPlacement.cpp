#include "yqlora/audio/AudioPlacement.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioSpatialNode.hpp"
#include "yqlora/audio/AudioVoice.hpp"

#include <algorithm>

namespace yqlora {

void placeVoice(
    AudioVoice& voice,
    const SpatialSound& sound,
    const AudioEmitter& emitter,
    float volume,
    float pitch,
    const AudioListenerFrame& frame,
    const AcousticPath& path
)
{
    const SpatialMix mix = spatialize(sound, emitter, frame.ear);
    voice.apply(volume * mix.gain, mix.pan, pitch * mix.pitch);
    SpatialNodeParams params;
    params.direction = mix.direction;
    params.spatial = std::clamp(sound.spatial, 0.0f, 1.0f);
    params.binaural = frame.binaural;
    if (sound.airAbsorption && frame.acoustics) {
        params.air = frame.acoustics->airAbsorption(mix.distance);
    }
    if (sound.speedOfSoundDelay) {
        params.delay = std::min(mix.distance / kSpeedOfSound, kMaxSoundDelay);
    }
    params.reverbSend = sound.reverbSend;
    params.occlusion = path.occlusion;
    params.transmission = path.transmission;
    params.around = path.around;
    params.ear = frame.ear;
    voice.setSpatial(params);
}

} // namespace yqlora
