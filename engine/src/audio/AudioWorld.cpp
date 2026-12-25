#include "yqlora/audio/AudioWorld.hpp"

#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AudioChoice.hpp"
#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioMixer.hpp"
#include "yqlora/audio/AudioPlacement.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/AudioSource.hpp"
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
        std::string bus;
        AudioEmitter emitter;
        float volume = 1.0f;
        SpatialSound spatial;
    };

    AudioListenerFrame frame;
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

bool AudioWorld::heldBus(std::string_view bus) const
{
    return held() && scene().services().audio().mixer().pausedWithGame(bus);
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
    return m_state->frame.ear.position;
}

std::vector<AudioBus> AudioWorld::effectiveBuses() const
{
    const EngineServices& services = scene().services();
    std::vector<AudioBus> buses = audioSettingsOf(services).buses();
    for (AudioBus& bus : buses) {
        bus.volume = services.audioChoice().chosenVolume(bus.name).value_or(bus.volume);
        const auto found = m_overrides.find(bus.name);
        if (found == m_overrides.end()) {
            continue;
        }
        bus.mute = found->second.muted.value_or(bus.mute);
        for (const auto& [index, effect] : found->second.effects) {
            if (index < bus.effects.size()) {
                bus.effects[index] = effect;
            }
        }
    }

    return buses;
}

void AudioWorld::applyBuses()
{
    scene().services().audio().mixer().apply(effectiveBuses());
}

void AudioWorld::setBusVolume(std::string_view bus, float volume)
{
    scene().services().audioChoice().setVolume(bus, volume);
}

float AudioWorld::busVolume(std::string_view bus) const
{
    const EngineServices& services = scene().services();
    const AudioBus* project = audioSettingsOf(services).bus(bus);

    return services.audioChoice().chosenVolume(bus).value_or(project ? project->volume : 1.0f);
}

void AudioWorld::setBusMuted(std::string_view bus, bool muted)
{
    m_overrides[std::string(bus)].muted = muted;
}

bool AudioWorld::busMuted(std::string_view bus) const
{
    const auto found = m_overrides.find(bus);
    if (found != m_overrides.end() && found->second.muted) {
        return *found->second.muted;
    }
    const AudioBus* project = audioSettingsOf(scene().services()).bus(bus);

    return project && project->mute;
}

bool AudioWorld::setBusEffect(std::string_view bus, std::size_t index, const AudioEffect& effect)
{
    const AudioBus* project = audioSettingsOf(scene().services()).bus(bus);
    if (!project || index >= project->effects.size()) {
        return false;
    }
    m_overrides[std::string(bus)].effects[index] = effect;

    return true;
}

std::optional<AudioEffect> AudioWorld::busEffect(std::string_view bus, std::size_t index) const
{
    const auto found = m_overrides.find(bus);
    if (found != m_overrides.end()) {
        if (const auto effect = found->second.effects.find(index); effect != found->second.effects.end()) {
            return effect->second;
        }
    }
    const AudioBus* project = audioSettingsOf(scene().services()).bus(bus);
    if (!project || index >= project->effects.size()) {
        return std::nullopt;
    }

    return project->effects[index];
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
    AudioListenerFrame& frame = m_state->frame;
    AudioEar& ear = frame.ear;
    const Vec3 position = node ? node->worldPosition() : Vec3(0.0f);
    ear.velocity = m_state->hasEar && deltaSeconds > 0.0f ? (position - ear.position) / deltaSeconds : Vec3(0.0f);
    ear.position = position;
    const AudioEar axes;
    ear.right = node ? glm::normalize(node->worldRight()) : axes.right;
    ear.up = node ? glm::normalize(node->worldUp()) : axes.up;
    ear.forward = node ? glm::normalize(node->worldForward()) : axes.forward;
    m_state->hasEar = true;
    const EngineServices& services = scene().services();
    frame.binaural = services.audioChoice().headphones(audioSettingsOf(services).binaural());
    frame.acoustics = &services.audio().acoustics();
}

std::unique_ptr<AudioVoice> AudioWorld::makeVoice(Ref<AudioClipAsset> clip, std::string_view bus)
{
    if (!audible() || clip.id == 0) {
        return nullptr;
    }
    const EngineServices& services = scene().services();
    auto data = services.resources().share<AudioClipData>(clip.id);
    if (!data) {
        return nullptr;
    }
    applyBuses();
    AudioMixer& mixer = services.audio().mixer();
    auto voice = std::make_unique<AudioVoice>(
        services.audio().engine(),
        std::move(data),
        mixer.group(bus),
        mixer.revision(),
        &services.audio().acoustics()
    );

    return voice->valid() ? std::move(voice) : nullptr;
}

void AudioWorld::place(AudioSource& source)
{
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    source.updateVoice(m_state->frame, 0.0f, heldBus(source.bus()));
}

bool AudioWorld::playOneShot(
    Ref<AudioClipAsset> clip,
    const Vec3& position,
    std::string_view bus,
    float volume,
    const SpatialSound& spatial
)
{
    auto voice = makeVoice(clip, bus);
    if (!voice) {
        return false;
    }
    State::OneShot shot{
        .voice = std::move(voice),
        .bus = std::string(bus),
        .emitter = AudioEmitter{.position = position},
        .volume = std::clamp(volume, 0.0f, 1.0f),
        .spatial = clamped(spatial),
    };
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    placeVoice(*shot.voice, shot.spatial, shot.emitter, shot.volume, 1.0f, m_state->frame);
    shot.voice->setHeld(heldBus(bus));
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
    applyBuses();
    updateEar(deltaSeconds);
    const AudioMixer& mixer = scene().services().audio().mixer();
    for (AudioSource* source : m_sources) {
        source->updateVoice(m_state->frame, deltaSeconds, heldBus(source->bus()));
        if (AudioVoice* voice = source->voice()) {
            voice->setOutput(mixer.group(source->bus()), mixer.revision());
        }
    }
    for (State::OneShot& shot : m_state->oneShots) {
        placeVoice(*shot.voice, shot.spatial, shot.emitter, shot.volume, 1.0f, m_state->frame);
        shot.voice->setHeld(heldBus(shot.bus));
        shot.voice->setOutput(mixer.group(shot.bus), mixer.revision());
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
