#include "yqlora/audio/AudioSpatial.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Предел скорости вдоль луча в долях скорости звука: ближе к ней допплер
// уходит в бесконечность.
constexpr float kMaxDopplerShare = 0.9f;

float coneGain(const SpatialSound& sound, const Vec3& forward, const Vec3& toEar)
{
    if (sound.coneInnerAngle >= kFullConeAngle && sound.coneOuterAngle >= kFullConeAngle) {
        return 1.0f;
    }
    const float angle = glm::degrees(std::acos(std::clamp(glm::dot(forward, toEar), -1.0f, 1.0f)));
    const float inner = sound.coneInnerAngle * 0.5f;
    const float outer = std::max(sound.coneOuterAngle * 0.5f, inner);
    if (angle <= inner) {
        return 1.0f;
    }
    if (angle >= outer || outer <= inner) {
        return sound.coneOuterVolume;
    }
    const float t = (angle - inner) / (outer - inner);

    return 1.0f + (sound.coneOuterVolume - 1.0f) * t;
}

float dopplerPitch(float factor, const Vec3& toSource, const AudioEmitter& emitter, const AudioEar& ear)
{
    if (factor <= 0.0f) {
        return 1.0f;
    }
    const float limit = kSpeedOfSound * kMaxDopplerShare;
    // Слушатель идёт к источнику - выше; источник уходит от слушателя - ниже.
    const float listener = std::clamp(glm::dot(ear.velocity, toSource) * factor, -limit, limit);
    const float source = std::clamp(glm::dot(emitter.velocity, toSource) * factor, -limit, limit);

    return (kSpeedOfSound + listener) / (kSpeedOfSound + source);
}

} // namespace

float rolloffGain(const SpatialSound& sound, float distance)
{
    const float near = std::max(sound.minDistance, math::kEpsilon);
    const float far = std::max(sound.maxDistance, near);
    const float d = std::clamp(distance, near, far);
    switch (sound.rolloff) {
    case AudioRolloff::Inverse: return near / d;
    case AudioRolloff::Linear: return far > near ? 1.0f - (d - near) / (far - near) : 1.0f;
    case AudioRolloff::Exponential: return (near / d) * (near / d);
    case AudioRolloff::Custom:
        return sound.rolloffCurve.keys.empty() ? 1.0f : std::clamp(evaluate(sound.rolloffCurve, distance), 0.0f, 1.0f);
    }

    return 1.0f;
}

SpatialMix spatialize(const SpatialSound& sound, const AudioEmitter& emitter, const AudioEar& ear)
{
    const float spatial = std::clamp(sound.spatial, 0.0f, 1.0f);
    if (spatial <= 0.0f) {
        return SpatialMix{};
    }
    const Vec3 offset = emitter.position - ear.position;
    const float distance = glm::length(offset);
    SpatialMix full;
    full.gain = rolloffGain(sound, distance);
    full.distance = distance;
    if (distance > math::kEpsilon) {
        const Vec3 toSource = offset / distance;
        full.direction = {
            glm::dot(ear.right, toSource),
            glm::dot(ear.up, toSource),
            -glm::dot(ear.forward, toSource),
        };
        // Панорама - синус угла от взгляда слушателя: справа 1, слева -1.
        full.pan = std::clamp(glm::dot(ear.right, toSource), -1.0f, 1.0f);
        full.gain *= coneGain(sound, glm::normalize(emitter.forward), -toSource);
        full.pitch = dopplerPitch(sound.dopplerFactor, toSource, emitter, ear);
    }

    return {
        .gain = 1.0f + (full.gain - 1.0f) * spatial,
        .pan = full.pan * spatial,
        .pitch = 1.0f + (full.pitch - 1.0f) * spatial,
        .direction = full.direction,
        .distance = full.distance,
    };
}

} // namespace yqlora
