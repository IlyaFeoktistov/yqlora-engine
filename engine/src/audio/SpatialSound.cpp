#include "yqlora/audio/SpatialSound.hpp"

#include <glm/geometric.hpp>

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

Vec3 soundVelocity(const Vec3& from, const Vec3& to, float deltaSeconds)
{
    if (deltaSeconds <= 0.0f) {
        return Vec3(0.0f);
    }
    const Vec3 velocity = (to - from) / deltaSeconds;

    return glm::length(velocity) > kMaxDopplerSpeed ? Vec3(0.0f) : velocity;
}

} // namespace yqlora
