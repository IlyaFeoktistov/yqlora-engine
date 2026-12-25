#include "yqlora/audio/SpatialSound.hpp"

#include <algorithm>

namespace yqlora {

SpatialSound clamped(const SpatialSound& sound)
{
    SpatialSound result = sound;
    result.spatial = std::clamp(sound.spatial, 0.0f, 1.0f);
    result.minDistance = std::max(sound.minDistance, 0.0f);
    result.maxDistance = std::max(sound.maxDistance, result.minDistance);
    result.dopplerFactor = std::max(sound.dopplerFactor, 0.0f);
    result.coneInnerAngle = std::clamp(sound.coneInnerAngle, 0.0f, kFullConeAngle);
    result.coneOuterAngle = std::clamp(sound.coneOuterAngle, 0.0f, kFullConeAngle);
    result.coneOuterVolume = std::clamp(sound.coneOuterVolume, 0.0f, 1.0f);
    result.occlusionRadius = std::max(sound.occlusionRadius, 0.0f);
    result.reverbSend = std::clamp(sound.reverbSend, 0.0f, 1.0f);

    return result;
}

} // namespace yqlora
