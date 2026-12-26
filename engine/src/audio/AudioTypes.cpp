#include "yqlora/audio/AudioTypes.hpp"

#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/audio/FootstepSounds.hpp"
#include "yqlora/audio/ImpactSound.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <string>
#include <string_view>

namespace yqlora {

namespace {

// Поле SpatialSound компонента (источник, удар, шаги) как его свойство: в
// инспекторе и в коде по отдельности, а хранится и прижимается одной записью.
template <typename C, typename T, T SpatialSound::* Field>
auto getSpatial()
{
    return [](const C& component) {
        return component.spatialSound().*Field;
    };
}

template <typename C, typename T, T SpatialSound::* Field>
auto setSpatial()
{
    return [](C& component, T value) {
        SpatialSound spatial = component.spatialSound();
        spatial.*Field = value;
        component.setSpatialSound(spatial);
    };
}

// Описание поля звука в пространстве - одно на все компоненты с ним.
std::string spatialHelp(std::string_view field)
{
    return "help.SpatialSound." + std::string(field);
}

// Свойства SpatialSound компонента C - один список на всех.
template <typename C>
void addSpatialProperties(ClassTypeBuilder<C, Component>& builder)
{
    builder
        .property(
            "spatial",
            getSpatial<C, float, &SpatialSound::spatial>(),
            setSpatial<C, float, &SpatialSound::spatial>()
        )
        .range(0.0f, 1.0f)
        .tooltip(spatialHelp("spatial"))
        .property(
            "minDistance",
            getSpatial<C, float, &SpatialSound::minDistance>(),
            setSpatial<C, float, &SpatialSound::minDistance>()
        )
        .min(0.0f)
        .tooltip(spatialHelp("minDistance"))
        .property(
            "maxDistance",
            getSpatial<C, float, &SpatialSound::maxDistance>(),
            setSpatial<C, float, &SpatialSound::maxDistance>()
        )
        .min(0.0f)
        .tooltip(spatialHelp("maxDistance"))
        .property(
            "rolloff",
            getSpatial<C, AudioRolloff, &SpatialSound::rolloff>(),
            setSpatial<C, AudioRolloff, &SpatialSound::rolloff>()
        )
        .tooltip(spatialHelp("rolloff"))
        .property(
            "rolloffCurve",
            getSpatial<C, Curve, &SpatialSound::rolloffCurve>(),
            setSpatial<C, Curve, &SpatialSound::rolloffCurve>()
        )
        .shownWhen("rolloff", {"Custom"})
        .tooltip(spatialHelp("rolloffCurve"))
        .property(
            "airAbsorption",
            getSpatial<C, bool, &SpatialSound::airAbsorption>(),
            setSpatial<C, bool, &SpatialSound::airAbsorption>()
        )
        .tooltip(spatialHelp("airAbsorption"))
        .property(
            "occlusion",
            getSpatial<C, bool, &SpatialSound::occlusion>(),
            setSpatial<C, bool, &SpatialSound::occlusion>()
        )
        .tooltip(spatialHelp("occlusion"))
        .property(
            "occlusionRadius",
            getSpatial<C, float, &SpatialSound::occlusionRadius>(),
            setSpatial<C, float, &SpatialSound::occlusionRadius>()
        )
        .min(0.0f)
        .tooltip(spatialHelp("occlusionRadius"))
        .property(
            "reverbSend",
            getSpatial<C, float, &SpatialSound::reverbSend>(),
            setSpatial<C, float, &SpatialSound::reverbSend>()
        )
        .range(0.0f, 1.0f)
        .tooltip(spatialHelp("reverbSend"))
        .property(
            "speedOfSoundDelay",
            getSpatial<C, bool, &SpatialSound::speedOfSoundDelay>(),
            setSpatial<C, bool, &SpatialSound::speedOfSoundDelay>()
        )
        .tooltip(spatialHelp("speedOfSoundDelay"))
        .property(
            "dopplerFactor",
            getSpatial<C, float, &SpatialSound::dopplerFactor>(),
            setSpatial<C, float, &SpatialSound::dopplerFactor>()
        )
        .min(0.0f)
        .tooltip(spatialHelp("dopplerFactor"))
        .property(
            "coneInnerAngle",
            getSpatial<C, float, &SpatialSound::coneInnerAngle>(),
            setSpatial<C, float, &SpatialSound::coneInnerAngle>(),
            PropertyHint::Angle
        )
        .range(0.0f, kFullConeAngle)
        .tooltip(spatialHelp("coneInnerAngle"))
        .property(
            "coneOuterAngle",
            getSpatial<C, float, &SpatialSound::coneOuterAngle>(),
            setSpatial<C, float, &SpatialSound::coneOuterAngle>(),
            PropertyHint::Angle
        )
        .range(0.0f, kFullConeAngle)
        .tooltip(spatialHelp("coneOuterAngle"))
        .property(
            "coneOuterVolume",
            getSpatial<C, float, &SpatialSound::coneOuterVolume>(),
            setSpatial<C, float, &SpatialSound::coneOuterVolume>()
        )
        .range(0.0f, 1.0f)
        .tooltip(spatialHelp("coneOuterVolume"));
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
        .property("hearFrom", &AudioListener::hearFrom)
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
    auto source = registry.registerComponent<AudioSource>();
    source.category(std::string(categories::kAudio))
        .property("clip", &AudioSource::clip, &AudioSource::setClip)
        .property("volume", &AudioSource::volume, &AudioSource::setVolume, PropertyHint::Volume)
        .range(0.0f, 1.0f)
        .property("pitch", &AudioSource::pitch, &AudioSource::setPitch)
        .min(0.0f)
        .property("loop", &AudioSource::loop, &AudioSource::setLoop)
        .property("playOnStart", &AudioSource::playOnStart, &AudioSource::setPlayOnStart)
        .property("bus", &AudioSource::bus, &AudioSource::setBus, PropertyHint::AudioBusName)
        .property("priority", &AudioSource::priority, &AudioSource::setPriority)
        .range(0, kMaxAudioPriority);
    addSpatialProperties(source);
    source.method("play", &AudioSource::play)
        .method("stop", &AudioSource::stop)
        .method("pause", &AudioSource::pause)
        .method("resume", &AudioSource::resume)
        .method("isPlaying", &AudioSource::isPlaying)
        .method("isPaused", &AudioSource::isPaused)
        .method("time", &AudioSource::time)
        .method("seek", &AudioSource::seek, {{"seconds"}})
        .event("onFinished", &AudioSource::onFinished);

    auto impact = registry.registerComponent<ImpactSound>();
    impact.category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .requiresComponent<RigidBody>()
        .property("clips", &ImpactSound::clips, &ImpactSound::setClips)
        .property("surfaces", &ImpactSound::surfaces, &ImpactSound::setSurfaces)
        .property("bus", &ImpactSound::bus, &ImpactSound::setBus, PropertyHint::AudioBusName)
        .property("volume", &ImpactSound::volume, &ImpactSound::setVolume, PropertyHint::Volume)
        .range(0.0f, 1.0f)
        .property("minImpulse", &ImpactSound::minImpulse, &ImpactSound::setMinImpulse)
        .min(0.0f)
        .property("fullImpulse", &ImpactSound::fullImpulse, &ImpactSound::setFullImpulse)
        .min(0.0f)
        .property("pitchVariation", &ImpactSound::pitchVariation, &ImpactSound::setPitchVariation)
        .range(0.0f, 1.0f)
        .property("cooldown", &ImpactSound::cooldown, &ImpactSound::setCooldown)
        .min(0.0f);
    addSpatialProperties(impact);
    impact.method("play", &ImpactSound::play, {{"impulse"}, {"point"}, {"material"}})
        .method("lastClip", &ImpactSound::lastClip)
        .method("lastVolume", &ImpactSound::lastVolume);

    auto steps = registry.registerComponent<FootstepSounds>();
    steps.category(std::string(categories::kAudio))
        .requiresNode<Node3D>()
        .property("clips", &FootstepSounds::clips, &FootstepSounds::setClips)
        .property("surfaces", &FootstepSounds::surfaces, &FootstepSounds::setSurfaces)
        .property("bus", &FootstepSounds::bus, &FootstepSounds::setBus, PropertyHint::AudioBusName)
        .property("volume", &FootstepSounds::volume, &FootstepSounds::setVolume, PropertyHint::Volume)
        .range(0.0f, 1.0f)
        .property(
            "landingVolume",
            &FootstepSounds::landingVolume,
            &FootstepSounds::setLandingVolume,
            PropertyHint::Volume
        )
        .range(0.0f, 1.0f)
        .property("stride", &FootstepSounds::stride, &FootstepSounds::setStride)
        .min(0.0f)
        .property("pitchVariation", &FootstepSounds::pitchVariation, &FootstepSounds::setPitchVariation)
        .range(0.0f, 1.0f)
        .property("groundLayers", &FootstepSounds::groundLayers, &FootstepSounds::setGroundLayers, PropertyHint::Layers)
        .property("groundDistance", &FootstepSounds::groundDistance, &FootstepSounds::setGroundDistance)
        .min(0.0f)
        .property("feet", &FootstepSounds::feet, &FootstepSounds::setFeet);
    addSpatialProperties(steps);
    steps.method("step", &FootstepSounds::step)
        .method("grounded", &FootstepSounds::grounded)
        .method("lastClip", &FootstepSounds::lastClip)
        .method("lastVolume", &FootstepSounds::lastVolume);
}

} // namespace yqlora
