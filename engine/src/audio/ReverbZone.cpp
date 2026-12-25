#include "yqlora/audio/ReverbZone.hpp"

#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

ReverbPreset clamped(const ReverbPreset& preset)
{
    return {
        .computed = std::clamp(preset.computed, 0.0f, 1.0f),
        .level = std::clamp(preset.level, 0.0f, 1.0f),
        .decay = std::clamp(preset.decay, kMinZoneDecay, kMaxZoneDecay),
        .damping = std::clamp(preset.damping, 0.0f, 1.0f),
        .roomSize = std::clamp(preset.roomSize, 0.0f, kMaxZoneRoomSize),
        .echoLevel = std::clamp(preset.echoLevel, 0.0f, 1.0f),
        .echoDelay = std::clamp(preset.echoDelay, 0.0f, kMaxZoneEchoDelay),
        .echoFeedback = std::clamp(preset.echoFeedback, 0.0f, kMaxZoneEchoFeedback),
    };
}

float mix(float from, float to, float t)
{
    return from + (to - from) * t;
}

} // namespace

void ReverbZone::onEnterScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->add(*this);
    }
}

void ReverbZone::onExitScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->remove(*this);
    }
}

ReverbPreset blendReverbZones(std::vector<ReverbZoneSample> zones)
{
    std::ranges::stable_sort(zones, {}, &ReverbZoneSample::priority);
    ReverbPreset result = kNoReverbZone;
    float covered = 0.0f;
    for (const ReverbZoneSample& zone : zones) {
        const float weight = std::clamp(zone.weight, 0.0f, 1.0f);
        if (weight <= 0.0f) {
            continue;
        }
        const ReverbPreset preset = clamped(zone.preset);
        covered += weight * (1.0f - covered);
        const float share = weight / covered;
        result.computed = mix(result.computed, preset.computed, weight);
        result.level = mix(result.level, preset.level, weight);
        result.echoLevel = mix(result.echoLevel, preset.echoLevel, weight);
        result.decay = mix(result.decay, preset.decay, share);
        result.damping = mix(result.damping, preset.damping, share);
        result.roomSize = mix(result.roomSize, preset.roomSize, share);
        result.echoDelay = mix(result.echoDelay, preset.echoDelay, share);
        result.echoFeedback = mix(result.echoFeedback, preset.echoFeedback, share);
    }

    return result;
}

} // namespace yqlora
