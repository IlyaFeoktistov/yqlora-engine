#include "yqlora/audio/AudioWorld.hpp"

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/AudioSpatial.hpp"
#include "yqlora/audio/AudioVoice.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <utility>

namespace yqlora {

namespace {

// Голос в очереди лимита: важность и громкость, по ним выбираются звучащие.
struct VoiceRank {
    AudioVoice* voice = nullptr;
    int priority = 0;
};

} // namespace

struct AudioWorld::State {
    struct OneShot {
        std::unique_ptr<AudioVoice> voice;
        AudioEmitter emitter;
        float volume = 1.0f;
        SpatialSound spatial;
    };

    AudioEar ear;
    bool hasEar = false;
    std::vector<OneShot> oneShots;
};

AudioWorld::AudioWorld(Scene& scene)
    : SceneSystem(scene)
    , m_state(std::make_unique<State>())
{
}

AudioWorld::~AudioWorld() = default;

bool AudioWorld::audible() const
{
    return scene().playing();
}

bool AudioWorld::held() const
{
    return scene().time().scale() <= 0.0f;
}

void AudioWorld::add(AudioSource& source)
{
    if (std::ranges::find(m_sources, &source) == m_sources.end()) {
        m_sources.push_back(&source);
    }
}

void AudioWorld::remove(const AudioSource& source)
{
    std::erase(m_sources, &source);
}

void AudioWorld::add(AudioListener& listener)
{
    if (std::ranges::find(m_listeners, &listener) == m_listeners.end()) {
        m_listeners.push_back(&listener);
    }
}

void AudioWorld::remove(const AudioListener& listener)
{
    std::erase(m_listeners, &listener);
}

Vec3 AudioWorld::listenerPosition() const
{
    return m_state->ear.position;
}

void AudioWorld::updateEar(float deltaSeconds)
{
    const Node3D* node = nullptr;
    for (const AudioListener* listener : m_listeners) {
        if (listener->activeAndEnabled()) {
            node = dynamic_cast<const Node3D*>(listener->owner());
            if (node) {
                break;
            }
        }
    }
    if (!node) {
        const RenderSystem* render = scene().system<RenderSystem>();
        node = render ? render->mainCamera() : nullptr;
    }
    AudioEar& ear = m_state->ear;
    const Vec3 position = node ? node->worldPosition() : Vec3(0.0f);
    ear.velocity = m_state->hasEar && deltaSeconds > 0.0f ? (position - ear.position) / deltaSeconds : Vec3(0.0f);
    ear.position = position;
    ear.right = node ? glm::normalize(node->worldRight()) : AudioEar{}.right;
    m_state->hasEar = true;
}

void AudioWorld::place(AudioSource& source)
{
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    source.updateVoice(m_state->ear, 0.0f, held());
}

bool AudioWorld::playOneShot(Ref<AudioClipAsset> clip, const Vec3& position, float volume, const SpatialSound& spatial)
{
    if (!audible() || clip.id == 0) {
        return false;
    }
    auto data = scene().services().resources().share<AudioClipData>(clip.id);
    if (!data) {
        return false;
    }
    State::OneShot shot{
        .voice = std::make_unique<AudioVoice>(scene().services().audio().engine(), std::move(data)),
        .emitter = AudioEmitter{.position = position},
        .volume = std::clamp(volume, 0.0f, 1.0f),
        .spatial = clamped(spatial),
    };
    if (!shot.voice->valid()) {
        return false;
    }
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    const SpatialMix mix = spatialize(shot.spatial, shot.emitter, m_state->ear);
    shot.voice->apply(shot.volume * mix.gain, mix.pan, mix.pitch);
    shot.voice->setHeld(held());
    shot.voice->play();
    m_state->oneShots.push_back(std::move(shot));

    return true;
}

std::size_t AudioWorld::oneShotCount() const
{
    return m_state->oneShots.size();
}

void AudioWorld::limitVoices()
{
    std::vector<VoiceRank> ranks;
    for (const AudioSource* source : m_sources) {
        if (AudioVoice* voice = source->voice(); voice && voice->playing() && !voice->paused()) {
            ranks.push_back({voice, source->priority()});
        }
    }
    for (const State::OneShot& shot : m_state->oneShots) {
        if (shot.voice->playing()) {
            ranks.push_back({shot.voice.get(), kDefaultAudioPriority});
        }
    }
    // Стабильно: из равных остаются звучать те, что уже звучали раньше в списке.
    std::ranges::stable_sort(ranks, [](const VoiceRank& a, const VoiceRank& b) {
        if (a.priority != b.priority) {
            return a.priority > b.priority;
        }

        return a.voice->loudness() > b.voice->loudness();
    });
    const auto limit = static_cast<std::size_t>(audioSettingsOf(scene().services()).maxVoices());
    for (std::size_t i = 0; i < ranks.size(); ++i) {
        ranks[i].voice->setVirtual(i >= limit);
    }
}

void AudioWorld::lateUpdate(float deltaSeconds)
{
    if (!audible()) {
        return;
    }
    updateEar(deltaSeconds);
    const bool paused = held();
    for (AudioSource* source : m_sources) {
        source->updateVoice(m_state->ear, deltaSeconds, paused);
    }
    for (State::OneShot& shot : m_state->oneShots) {
        const SpatialMix mix = spatialize(shot.spatial, shot.emitter, m_state->ear);
        shot.voice->apply(shot.volume * mix.gain, mix.pan, mix.pitch);
        shot.voice->setHeld(paused);
        shot.voice->advance(deltaSeconds);
    }
    limitVoices();
    std::erase_if(m_state->oneShots, [](State::OneShot& shot) {
        return shot.voice->takeFinished() || !shot.voice->playing();
    });
    // Подписчик onFinished может остановить или убрать источники: обход копии.
    const std::vector<AudioSource*> sources = m_sources;
    for (AudioSource* source : sources) {
        if (std::ranges::find(m_sources, source) != m_sources.end()) {
            source->finishFrame();
        }
    }
}

} // namespace yqlora
