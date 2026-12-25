#include "yqlora/audio/AudioSource.hpp"

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/audio/AudioVoice.hpp"
#include "yqlora/audio/AudioWorld.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Ниже звук стоит на месте (AudioVoice прижимает так же).
constexpr float kMinSourcePitch = 0.01f;

AudioWorld* worldOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<AudioWorld>() : nullptr;
}

} // namespace

AudioSource::AudioSource() = default;

AudioSource::~AudioSource() = default;

void AudioSource::setVolume(float volume)
{
    m_volume = std::clamp(volume, 0.0f, 1.0f);
}

void AudioSource::setPitch(float pitch)
{
    m_pitch = std::max(pitch, kMinSourcePitch);
}

void AudioSource::setLoop(bool loop)
{
    m_loop = loop;
    if (m_voice) {
        m_voice->setLooping(loop);
    }
}

void AudioSource::setPriority(int priority)
{
    m_priority = std::clamp(priority, 0, kMaxAudioPriority);
}

void AudioSource::setSpatialSound(const SpatialSound& spatial)
{
    m_spatial = clamped(spatial);
}

void AudioSource::play()
{
    AudioWorld* world = worldOf(*this);
    if (!world || !world->audible() || !activeAndEnabled()) {
        return;
    }
    m_voice.reset();
    if (m_clip.id == 0) {
        return;
    }
    Scene& scene = *owner()->scene();
    auto clip = scene.services().resources().share<AudioClipData>(m_clip.id);
    if (!clip) {
        log::warn("AudioSource on '{}': the clip is not loaded, nothing plays", owner()->name());

        return;
    }
    auto voice = std::make_unique<AudioVoice>(scene.services().audio().engine(), std::move(clip));
    if (!voice->valid()) {
        return;
    }
    voice->setLooping(m_loop);
    m_voice = std::move(voice);
    m_hasLastPosition = false;
    world->place(*this);
    m_voice->play();
}

void AudioSource::stop()
{
    if (m_voice) {
        m_voice->stop();
    }
}

void AudioSource::pause()
{
    if (m_voice) {
        m_voice->setPaused(true);
    }
}

void AudioSource::resume()
{
    if (m_voice) {
        m_voice->setPaused(false);
    }
}

bool AudioSource::isPlaying() const
{
    return m_voice && m_voice->playing();
}

bool AudioSource::isPaused() const
{
    return isPlaying() && m_voice->paused();
}

float AudioSource::time() const
{
    return m_voice ? static_cast<float>(m_voice->time()) : 0.0f;
}

void AudioSource::seek(float seconds)
{
    if (m_voice) {
        m_voice->seek(seconds);
    }
}

AudioVoice* AudioSource::voice() const
{
    return m_voice && m_voice->playing() ? m_voice.get() : nullptr;
}

void AudioSource::updateVoice(const AudioEar& ear, float deltaSeconds, bool held)
{
    if (!m_voice) {
        return;
    }
    AudioEmitter emitter;
    SpatialSound spatial = m_spatial;
    if (const auto* node = dynamic_cast<const Node3D*>(owner())) {
        emitter.position = node->worldPosition();
        emitter.forward = node->worldForward();
        if (m_hasLastPosition && deltaSeconds > 0.0f) {
            emitter.velocity = (emitter.position - m_lastPosition) / deltaSeconds;
        }
        m_lastPosition = emitter.position;
        m_hasLastPosition = true;
    } else {
        // Узел без положения звучит плоско.
        spatial.spatial = 0.0f;
    }
    const SpatialMix mix = spatialize(spatial, emitter, ear);
    m_voice->apply(m_volume * mix.gain, mix.pan, m_pitch * mix.pitch);
    m_voice->setHeld(held);
    m_voice->advance(deltaSeconds);
}

void AudioSource::finishFrame()
{
    if (m_voice && m_voice->takeFinished()) {
        onFinished.emit();
    }
}

void AudioSource::onStart()
{
    if (m_playOnStart) {
        play();
    }
}

void AudioSource::onEnterScene()
{
    if (AudioWorld* world = worldOf(*this)) {
        world->add(*this);
    }
}

void AudioSource::onExitScene()
{
    m_voice.reset();
    if (AudioWorld* world = worldOf(*this)) {
        world->remove(*this);
    }
}

void AudioSource::onDisable()
{
    stop();
}

} // namespace yqlora
