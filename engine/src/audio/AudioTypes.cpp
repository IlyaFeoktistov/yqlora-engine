#include "yqlora/audio/AudioTypes.hpp"

#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

namespace yqlora {

namespace {

// Поле SpatialSound источника как его свойство: в инспекторе и в коде по
// отдельности, а хранится и прижимается одной записью.
template <typename T, T SpatialSound::* Field>
auto getSpatial()
{
    return [](const AudioSource& source) {
        return source.spatialSound().*Field;
    };
}

template <typename T, T SpatialSound::* Field>
auto setSpatial()
{
    return [](AudioSource& source, T value) {
        SpatialSound spatial = source.spatialSound();
        spatial.*Field = value;
        source.setSpatialSound(spatial);
    };
}

} // namespace

void registerAudioTypes(TypeRegistry& registry)
{
    registry.registerSystem<AudioWorld>();
    registry.registerSettings<AudioSettings>("audio")
        .property("buses", &AudioSettings::buses, &AudioSettings::setBuses)
        // Шины показывает дерево раздела Audio в настройках проекта, не таблица.
        .notShown()
        .property("binaural", &AudioSettings::binaural, &AudioSettings::setBinaural)
        .property("occlusion", &AudioSettings::occlusion, &AudioSettings::setOcclusion)
        .property("reflections", &AudioSettings::reflections, &AudioSettings::setReflections)
        .property("pathing", &AudioSettings::pathing, &AudioSettings::setPathing)
        .property(
            "occlusionLayers",
            &AudioSettings::occlusionLayers,
            &AudioSettings::setOcclusionLayers,
            PropertyHint::Layers
        )
        .property("acousticRaysPerFrame", &AudioSettings::acousticRaysPerFrame, &AudioSettings::setAcousticRaysPerFrame)
        .range(0, kMaxAcousticRays)
        .property("maxVoices", &AudioSettings::maxVoices, &AudioSettings::setMaxVoices)
        .range(kMinVoices, kMaxVoices);
    registry.registerComponent<AudioListener>()
        .category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .property("ignore", &AudioListener::ignore);
    registry.registerComponent<ReverbZone>()
        .category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .property("shape", &ReverbZone::shape)
        .property("priority", &ReverbZone::priority)
        .property("weight", &ReverbZone::weight)
        .range(0.0f, 1.0f)
        .property("preset", &ReverbZone::preset);
    registry.registerComponent<AcousticProbes>()
        .category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .property("size", &AcousticProbes::size)
        .property("spacing", &AcousticProbes::spacing)
        .min(kMinProbeSpacing)
        .property("height", &AcousticProbes::height)
        .min(0.0f)
        .property("data", &AcousticProbes::data);
    registry.registerComponent<AmbientZone>()
        .category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .property("shape", &AmbientZone::shape)
        .property("clip", &AmbientZone::clip)
        .property("volume", &AmbientZone::volume, PropertyHint::Volume)
        .range(0.0f, 1.0f)
        .property("bus", &AmbientZone::bus, PropertyHint::AudioBusName)
        .property("priority", &AmbientZone::priority)
        .property("weight", &AmbientZone::weight)
        .range(0.0f, 1.0f);
    registry.registerComponent<AudioSource>()
        .category(std::string(categories::kAudio))
        .property("clip", &AudioSource::clip, &AudioSource::setClip)
        .property("volume", &AudioSource::volume, &AudioSource::setVolume, PropertyHint::Volume)
        .range(0.0f, 1.0f)
        .property("pitch", &AudioSource::pitch, &AudioSource::setPitch)
        .min(0.0f)
        .property("loop", &AudioSource::loop, &AudioSource::setLoop)
        .property("playOnStart", &AudioSource::playOnStart, &AudioSource::setPlayOnStart)
        .property("bus", &AudioSource::bus, &AudioSource::setBus, PropertyHint::AudioBusName)
        .property("priority", &AudioSource::priority, &AudioSource::setPriority)
        .range(0, kMaxAudioPriority)
        .property("spatial", getSpatial<float, &SpatialSound::spatial>(), setSpatial<float, &SpatialSound::spatial>())
        .range(0.0f, 1.0f)
        .property(
            "minDistance",
            getSpatial<float, &SpatialSound::minDistance>(),
            setSpatial<float, &SpatialSound::minDistance>()
        )
        .min(0.0f)
        .property(
            "maxDistance",
            getSpatial<float, &SpatialSound::maxDistance>(),
            setSpatial<float, &SpatialSound::maxDistance>()
        )
        .min(0.0f)
        .property(
            "rolloff",
            getSpatial<AudioRolloff, &SpatialSound::rolloff>(),
            setSpatial<AudioRolloff, &SpatialSound::rolloff>()
        )
        .property(
            "rolloffCurve",
            getSpatial<Curve, &SpatialSound::rolloffCurve>(),
            setSpatial<Curve, &SpatialSound::rolloffCurve>()
        )
        .shownWhen("rolloff", {"Custom"})
        .property(
            "airAbsorption",
            getSpatial<bool, &SpatialSound::airAbsorption>(),
            setSpatial<bool, &SpatialSound::airAbsorption>()
        )
        .property(
            "occlusion",
            getSpatial<bool, &SpatialSound::occlusion>(),
            setSpatial<bool, &SpatialSound::occlusion>()
        )
        .property(
            "occlusionRadius",
            getSpatial<float, &SpatialSound::occlusionRadius>(),
            setSpatial<float, &SpatialSound::occlusionRadius>()
        )
        .min(0.0f)
        .property(
            "reverbSend",
            getSpatial<float, &SpatialSound::reverbSend>(),
            setSpatial<float, &SpatialSound::reverbSend>()
        )
        .range(0.0f, 1.0f)
        .property(
            "speedOfSoundDelay",
            getSpatial<bool, &SpatialSound::speedOfSoundDelay>(),
            setSpatial<bool, &SpatialSound::speedOfSoundDelay>()
        )
        .property(
            "dopplerFactor",
            getSpatial<float, &SpatialSound::dopplerFactor>(),
            setSpatial<float, &SpatialSound::dopplerFactor>()
        )
        .min(0.0f)
        .property(
            "coneInnerAngle",
            getSpatial<float, &SpatialSound::coneInnerAngle>(),
            setSpatial<float, &SpatialSound::coneInnerAngle>(),
            PropertyHint::Angle
        )
        .range(0.0f, kFullConeAngle)
        .property(
            "coneOuterAngle",
            getSpatial<float, &SpatialSound::coneOuterAngle>(),
            setSpatial<float, &SpatialSound::coneOuterAngle>(),
            PropertyHint::Angle
        )
        .range(0.0f, kFullConeAngle)
        .property(
            "coneOuterVolume",
            getSpatial<float, &SpatialSound::coneOuterVolume>(),
            setSpatial<float, &SpatialSound::coneOuterVolume>()
        )
        .range(0.0f, 1.0f)
        .method("play", &AudioSource::play)
        .method("stop", &AudioSource::stop)
        .method("pause", &AudioSource::pause)
        .method("resume", &AudioSource::resume)
        .method("isPlaying", &AudioSource::isPlaying)
        .method("isPaused", &AudioSource::isPaused)
        .method("time", &AudioSource::time)
        .method("seek", &AudioSource::seek, {{"seconds"}})
        .event("onFinished", &AudioSource::onFinished);
}

} // namespace yqlora
