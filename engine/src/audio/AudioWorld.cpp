#include "yqlora/audio/AudioWorld.hpp"

#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AcousticProbes.hpp"
#include "yqlora/audio/AcousticSimulation.hpp"
#include "yqlora/audio/Acoustics.hpp"
#include "yqlora/audio/AmbientZone.hpp"
#include "yqlora/audio/AudioChoice.hpp"
#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/audio/AudioListener.hpp"
#include "yqlora/audio/AudioMixer.hpp"
#include "yqlora/audio/AudioOcclusion.hpp"
#include "yqlora/audio/AudioPlacement.hpp"
#include "yqlora/audio/AudioReverbNode.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/audio/AudioSource.hpp"
#include "yqlora/audio/AudioVoice.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <miniaudio.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <functional>
#include <limits>
#include <unordered_map>
#include <utility>

namespace yqlora {

namespace {

// Голос в очереди лимита: важность и громкость, по ним выбираются звучащие.
struct VoiceRank {
    AudioVoice* voice = nullptr;
    int priority = 0;
};

// Важность пути звука падает с расстоянием: на таком расстоянии вдвое.
constexpr float kOcclusionDistanceScale = 10.0f;
// Как быстро путь через стены догоняет новый расчёт, доля за секунду:
// звук, ушедший за стену, глохнет за доли секунды, а не скачком.
constexpr float kOcclusionResponse = 8.0f;

// Фон плоский: без расстояния, направления, стен и отзвука.
SpatialSound ambientSound()
{
    SpatialSound sound;
    sound.spatial = 0.0f;
    sound.dopplerFactor = 0.0f;
    sound.airAbsorption = false;
    sound.occlusion = false;
    sound.reverbSend = 0.0f;

    return sound;
}
// За сколько секунд фон из тишины выходит на полную громкость: вход в зону
// без края, включённая зона и смена слушателя не дают скачка.
constexpr float kAmbientFadeSeconds = 0.5f;

// Тише этого обход уже не слышно: эффект пути можно не считать.
constexpr float kAroundSilence = 1e-4f;

float mix(float from, float to, float t)
{
    return from + (to - from) * t;
}

// Отзвук и обход действуют, если включены и в проекте, и у игрока.
bool reflectionsOn(const EngineServices& services)
{
    return audioSettingsOf(services).reflections() && services.audioChoice().acoustics();
}

bool pathingOn(const EngineServices& services)
{
    return audioSettingsOf(services).pathing() && services.audioChoice().acoustics();
}

AcousticPath blend(const AcousticPath& from, const AcousticPath& to, float t)
{
    AcousticPath result;
    result.occlusion = mix(from.occlusion, to.occlusion, t);
    for (std::size_t band = 0; band < kAcousticBands; ++band) {
        result.transmission[band] = mix(from.transmission[band], to.transmission[band], t);
        result.around.eq[band] = mix(from.around.eq[band], to.around.eq[band], t);
    }
    // Новый обход звучит сразу со своего направления, ушедший - гаснет.
    const AroundPath& directions = to.around.found ? to.around : from.around;
    for (std::size_t channel = 0; channel < kAroundChannels; ++channel) {
        result.around.directions[channel] = from.around.found && to.around.found
                                                ? mix(from.around.directions[channel], to.around.directions[channel], t)
                                                : directions.directions[channel];
    }
    result.around.found = to.around.found || std::ranges::max(result.around.eq) > kAroundSilence;

    return result;
}

} // namespace

// Звук, которому нужен путь через стены в этот кадр.
struct AudioWorld::PathCandidate {
    const AudioVoice* voice = nullptr;
    Vec3 position{0.0f};
    NodeId node = 0;
    const SpatialSound* sound = nullptr;
    int priority = 0;
};

struct AudioWorld::State {
    struct OneShot {
        std::unique_ptr<AudioVoice> voice;
        std::string bus;
        AudioEmitter emitter;
        float volume = 1.0f;
        float pitch = 1.0f;
        SpatialSound spatial;
    };

    // Путь звука через стены: последний расчёт и сглаженный, который слышно.
    struct VoicePath {
        AcousticPath target;
        AcousticPath current;
        // Сколько секунд прошло с расчёта.
        float waited = 0.0f;
        // Источник путей вокруг препятствий в расчёте звука; 0 - нет.
        AcousticSimulation::PathSourceId aroundSource = 0;
        bool traced = false;
        bool seen = false;
    };

    // Голос фона зоны: создаётся, когда зону стало слышно, стоит на паузе,
    // пока её не слышно.
    struct AmbientVoice {
        std::unique_ptr<AudioVoice> voice;
        ResourceId clip = 0;
        std::string bus;
        float volume = 0.0f;
    };

    AudioListenerFrame frame;
    bool hasEar = false;
    std::unordered_map<const AmbientZone*, AmbientVoice> ambience;
    std::vector<OneShot> oneShots;
    std::unordered_map<const AudioVoice*, VoicePath> paths;
    int raysLastFrame = 0;
    // Отзвук вокруг слушателя: расчёт и узел, в который голоса шлют долю.
    // Узел уходит раньше расчёта: его отклик держит расчёт.
    std::unique_ptr<AcousticSimulation> simulation;
    std::unique_ptr<AudioReverbNode> reverbNode;
    std::uint64_t reverbOutputRevision = 0;
    bool reverbAttached = false;
    ReverbPreset zone = kNoReverbZone;

    ~State()
    {
        // Сначала голоса, подключённые к узлу отзвука, потом он сам.
        oneShots.clear();
        ambience.clear();
        reverbNode.reset();
        simulation.reset();
    }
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

void AudioWorld::add(ReverbZone& zone)
{
    if (std::ranges::find(m_zones, &zone) == m_zones.end()) {
        m_zones.push_back(&zone);
    }
}

void AudioWorld::remove(const ReverbZone& zone)
{
    std::erase(m_zones, &zone);
}

void AudioWorld::add(AcousticProbes& probes)
{
    if (std::ranges::find(m_probes, &probes) == m_probes.end()) {
        m_probes.push_back(&probes);
    }
}

void AudioWorld::remove(const AcousticProbes& probes)
{
    std::erase(m_probes, &probes);
}

bool AudioWorld::reverbBaked() const
{
    return m_state->simulation && m_state->simulation->baked();
}

std::shared_ptr<const AcousticProbeData> AudioWorld::probesAtListener() const
{
    const Vec3& point = m_state->frame.ear.position;
    for (const AcousticProbes* probes : m_probes) {
        if (probes->data.id == 0 || !probes->activeAndEnabled() || !probes->contains(point)) {
            continue;
        }
        if (auto data = scene().services().resources().share<AcousticProbeData>(probes->data.id)) {
            return data;
        }
    }

    return nullptr;
}

void AudioWorld::add(AmbientZone& zone)
{
    if (std::ranges::find(m_ambientZones, &zone) == m_ambientZones.end()) {
        m_ambientZones.push_back(&zone);
    }
}

void AudioWorld::remove(const AmbientZone& zone)
{
    std::erase(m_ambientZones, &zone);
    m_state->ambience.erase(&zone);
}

float AudioWorld::ambientVolume(const AmbientZone& zone) const
{
    const auto found = m_state->ambience.find(&zone);

    return found == m_state->ambience.end() ? 0.0f : found->second.volume;
}

void AudioWorld::updateAmbience(float deltaSeconds)
{
    const Vec3& point = m_state->frame.ear.position;
    std::vector<AmbientZoneSample> samples;
    samples.reserve(m_ambientZones.size());
    for (const AmbientZone* zone : m_ambientZones) {
        const auto* node = dynamic_cast<const Node3D*>(zone->owner());
        const bool heard = node && zone->activeAndEnabled() && zone->clip.id != 0;
        samples.push_back({zone->priority, heard ? zone->weight * zoneWeight(zone->shape, *node, point) : 0.0f});
    }
    const std::vector<float> shares = blendAmbientZones(samples);
    const float step = deltaSeconds / kAmbientFadeSeconds;
    const AudioMixer& mixer = scene().services().audio().mixer();
    for (std::size_t i = 0; i < m_ambientZones.size(); ++i) {
        const AmbientZone& zone = *m_ambientZones[i];
        State::AmbientVoice& ambient = m_state->ambience[&zone];
        const float target = std::clamp(zone.volume, 0.0f, 1.0f) * shares[i];
        ambient.volume = target > ambient.volume ? std::min(ambient.volume + step, target)
                                                 : std::max(ambient.volume - step, target);
        // Другой клип или шина - новый голос.
        if (ambient.voice && (ambient.clip != zone.clip.id || ambient.bus != zone.bus)) {
            ambient.voice.reset();
        }
        if (ambient.volume <= 0.0f) {
            if (ambient.voice) {
                ambient.voice->setPaused(true);
            }
            continue;
        }
        if (!ambient.voice) {
            ambient.voice = makeVoice(zone.clip, zone.bus);
            if (!ambient.voice) {
                continue;
            }
            ambient.clip = zone.clip.id;
            ambient.bus = zone.bus;
            ambient.voice->setLooping(true);
            ambient.voice->play();
        }
        ambient.voice->setPaused(false);
        placeVoice(
            *ambient.voice,
            ambientSound(),
            AudioEmitter{.position = point},
            ambient.volume,
            1.0f,
            m_state->frame
        );
        ambient.voice->setHeld(heldBus(zone.bus));
        ambient.voice->setOutput(mixer.group(zone.bus), mixer.revision());
        ambient.voice->advance(deltaSeconds);
    }
}

const ReverbPreset& AudioWorld::zoneReverb() const
{
    return m_state->zone;
}

ReverbPreset AudioWorld::blendZones() const
{
    const Vec3& point = m_state->frame.ear.position;
    std::vector<ReverbZoneSample> samples;
    for (const ReverbZone* zone : m_zones) {
        const auto* node = dynamic_cast<const Node3D*>(zone->owner());
        if (!node || !zone->activeAndEnabled()) {
            continue;
        }
        samples.push_back({zone->priority, zone->weight * zoneWeight(zone->shape, *node, point), zone->preset});
    }

    return blendReverbZones(std::move(samples));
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

const AudioListener* AudioWorld::activeListener() const
{
    for (const AudioListener* listener : m_listeners) {
        if (listener->activeAndEnabled() && dynamic_cast<const Node3D*>(listener->owner())) {
            return listener;
        }
    }

    return nullptr;
}

const Node3D* AudioWorld::hearingNode(const AudioListener& listener) const
{
    if (const auto* from = dynamic_cast<const Node3D*>(scene().find(listener.hearFrom))) {
        return from;
    }

    return dynamic_cast<const Node3D*>(listener.owner());
}

void AudioWorld::updateEar(float deltaSeconds)
{
    const AudioListener* listener = activeListener();
    const Node3D* node = listener ? dynamic_cast<const Node3D*>(listener->owner()) : nullptr;
    if (!node) {
        const RenderSystem* render = scene().system<RenderSystem>();
        node = render ? render->mainCamera() : nullptr;
    }
    const Node3D* hearing = listener ? hearingNode(*listener) : node;
    AudioListenerFrame& frame = m_state->frame;
    AudioEar& ear = frame.ear;
    const Vec3 position = hearing ? hearing->worldPosition() : Vec3(0.0f);
    ear.velocity = m_state->hasEar ? soundVelocity(ear.position, position, deltaSeconds) : Vec3(0.0f);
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
    ensureReverb();
    auto voice = std::make_unique<AudioVoice>(
        services.audio().engine(),
        std::move(data),
        mixer.group(bus),
        mixer.revision(),
        &services.audio().acoustics(),
        m_state->reverbNode ? m_state->reverbNode->node() : nullptr
    );

    return voice->valid() ? std::move(voice) : nullptr;
}

void AudioWorld::place(AudioSource& source)
{
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    source.updateVoice(m_state->frame, AcousticPath{}, 0.0f, heldBus(source.bus()));
}

bool AudioWorld::playOneShot(
    Ref<AudioClipAsset> clip,
    const Vec3& position,
    std::string_view bus,
    float volume,
    const SpatialSound& spatial,
    float pitch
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
        .pitch = std::max(pitch, 0.0f),
        .spatial = clamped(spatial),
    };
    if (!m_state->hasEar) {
        updateEar(0.0f);
    }
    placeVoice(*shot.voice, shot.spatial, shot.emitter, shot.volume, shot.pitch, m_state->frame);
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
    for (const auto& [zone, ambient] : m_state->ambience) {
        if (ambient.voice && ambient.voice->playing() && !ambient.voice->paused()) {
            ranks.push_back({ambient.voice.get(), kDefaultAudioPriority});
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

void AudioWorld::ensureReverb()
{
    const EngineServices& services = scene().services();
    const Acoustics& acoustics = services.audio().acoustics();
    if (!acoustics.ready()) {
        return;
    }
    // Узел нужен и зонам без расчёта по геометрии.
    if (!m_state->reverbNode) {
        auto node = std::make_unique<AudioReverbNode>(services.audio().engine(), acoustics);
        if (!node->valid()) {
            return;
        }
        m_state->reverbNode = std::move(node);
        m_state->reverbAttached = false;
    }
    if (!m_state->simulation && (reflectionsOn(services) || pathingOn(services))) {
        auto simulation = std::make_unique<AcousticSimulation>(acoustics);
        if (simulation->valid()) {
            m_state->simulation = std::move(simulation);
        }
    }
}

void AudioWorld::updateReverb(bool immediately)
{
    m_state->zone = blendZones();
    // Отзвук появляется с первым звуком (makeVoice): сцене без звуков он
    // ничего не стоит.
    if (!m_state->reverbNode) {
        return;
    }
    ensureReverb();
    const AudioMixer& mixer = scene().services().audio().mixer();
    // Отзвук - в Master, как и всё; группа могла быть создана заново.
    if (!m_state->reverbAttached || m_state->reverbOutputRevision != mixer.revision()) {
        if (void* master = mixer.group(kMasterBus)) {
            attachReverbOutput(master);
            m_state->reverbOutputRevision = mixer.revision();
            m_state->reverbAttached = true;
        }
    }
    const AudioSettings& settings = audioSettingsOf(scene().services());
    const bool reflections = reflectionsOn(scene().services()) && m_state->simulation;
    const AudioListenerFrame& frame = m_state->frame;
    if (m_state->simulation) {
        m_state->simulation->setEnabled(reflections, pathingOn(scene().services()));
        if (PhysicsWorld* physics = scene().system<PhysicsWorld>()) {
            // Неподвижный мир - без тел, которые двигают: их меши поток
            // двигает отдельно, мир из-за них не перестраивается.
            const std::uint64_t revision = physics->staticGeometryRevision();
            m_state->simulation->setGeometry(
                revision,
                [&](const auto& visit) {
                    physics->forEachStaticTriangle(settings.occlusionLayers(), visit, kAcousticTerrainCell, false);
                },
                immediately
            );
            std::vector<AcousticSimulation::MovedBody> moved;
            physics->forEachMovedStatic(settings.occlusionLayers(), [&](NodeRef body, const Pose& pose) {
                moved.push_back({.id = body.id, .pose = pose});
            });
            m_state->simulation->setMovedBodies(revision, moved, [&](std::uint64_t body, const auto& visit) {
                physics->forEachBodyTriangle(NodeRef{body}, visit);
            });
        }
        m_state->simulation->setListener(frame.ear);
        m_state->simulation->setProbes(probesAtListener());
    }
    const ReverbResponse response = reflections ? m_state->simulation->response() : ReverbResponse{};
    m_state->reverbNode->setParams({response, m_state->zone, frame.ear, frame.binaural});
}

void AudioWorld::attachReverbOutput(void* master)
{
    ma_node_attach_output_bus(m_state->reverbNode->node(), 0, master, 0);
}

void AudioWorld::simulateReflectionsNow()
{
    ensureReverb();
    // Первый раз - отдать геометрию и слушателя, второй - забрать отклик.
    updateReverb(true);
    if (m_state->simulation) {
        m_state->simulation->simulateNow();
        updateReverb();
    }
}

int AudioWorld::raysLastFrame() const
{
    return m_state->raysLastFrame;
}

const AcousticPath& AudioWorld::pathOf(const AudioVoice* voice) const
{
    static const AcousticPath open;
    const auto found = m_state->paths.find(voice);

    return found != m_state->paths.end() ? found->second.current : open;
}

void AudioWorld::tracePaths(float deltaSeconds)
{
    std::vector<PathCandidate> candidates;
    for (const AudioSource* source : m_sources) {
        const AudioVoice* voice = source->voice();
        const auto* node = dynamic_cast<const Node3D*>(source->owner());
        if (voice && node) {
            candidates.push_back(
                {voice, node->worldPosition(), node->id(), &source->spatialSound(), source->priority()}
            );
        }
    }
    for (const State::OneShot& shot : m_state->oneShots) {
        candidates.push_back({shot.voice.get(), shot.emitter.position, 0, &shot.spatial, kDefaultAudioPriority});
    }
    const AudioSettings& settings = audioSettingsOf(scene().services());
    const AudioEar& ear = m_state->frame.ear;
    // Тела узла, откуда слышно, и его предков звук от ушей не закрывают.
    NodeId listenerNode = 0;
    NodeId listenerIgnore = 0;
    if (const AudioListener* listener = activeListener()) {
        listenerNode = hearingNode(*listener)->id();
        listenerIgnore = listener->ignore.id;
    }
    for (auto& [voice, path] : m_state->paths) {
        path.seen = false;
    }
    // Кому считать: давно не считанные, важные и близкие первыми, новые -
    // раньше всех.
    std::vector<std::pair<float, const PathCandidate*>> queue;
    for (const PathCandidate& candidate : candidates) {
        State::VoicePath& path = m_state->paths[candidate.voice];
        path.seen = true;
        path.waited += deltaSeconds;
        if (!settings.occlusion() || !candidate.sound->occlusion || candidate.sound->spatial <= 0.0f) {
            path.target = {};
            path.traced = true;
            continue;
        }
        const float distance = glm::length(candidate.position - ear.position);
        const float score = path.traced ? path.waited * static_cast<float>(candidate.priority + 1)
                                              / (1.0f + distance / kOcclusionDistanceScale)
                                        : std::numeric_limits<float>::max();
        queue.emplace_back(score, &candidate);
    }
    std::ranges::stable_sort(queue, std::greater<>{}, &std::pair<float, const PathCandidate*>::first);
    int rays = 0;
    for (const auto& [score, candidate] : queue) {
        if (rays + kOcclusionRays > settings.acousticRaysPerFrame()) {
            break;
        }
        rays += kOcclusionRays;
        State::VoicePath& path = m_state->paths[candidate->voice];
        path.target = traceAcousticPath(
            scene(),
            {
                .source = candidate->position,
                .listener = ear.position,
                .radius = candidate->sound->occlusionRadius,
                .layers = settings.occlusionLayers(),
                .sourceNode = candidate->node,
                .listenerNode = listenerNode,
                .listenerIgnore = listenerIgnore,
            }
        );
        if (!path.traced) {
            path.current = path.target;
        }
        path.traced = true;
        path.waited = 0.0f;
    }
    m_state->raysLastFrame = rays;
    traceAround(candidates);
    const float t = std::min(1.0f, deltaSeconds * kOcclusionResponse);
    std::erase_if(m_state->paths, [&](auto& entry) {
        auto& [voice, path] = entry;
        path.current = blend(path.current, path.target, t);
        if (!path.seen && path.aroundSource != 0 && m_state->simulation) {
            m_state->simulation->removePathSource(path.aroundSource);
        }

        return !path.seen;
    });
}

void AudioWorld::traceAround(const std::vector<PathCandidate>& candidates)
{
    AcousticSimulation* simulation = m_state->simulation.get();
    const bool pathing = simulation && pathingOn(scene().services());
    for (const PathCandidate& candidate : candidates) {
        State::VoicePath& path = m_state->paths[candidate.voice];
        if (!pathing || candidate.sound->spatial <= 0.0f) {
            if (path.aroundSource != 0 && simulation) {
                simulation->removePathSource(path.aroundSource);
            }
            path.aroundSource = 0;
            path.target.around = {};
            continue;
        }
        if (path.aroundSource == 0) {
            path.aroundSource = simulation->addPathSource();
        }
        simulation->setPathSource(path.aroundSource, candidate.position);
        path.target.around = simulation->around(path.aroundSource);
    }
}

void AudioWorld::lateUpdate(float deltaSeconds)
{
    if (!audible()) {
        return;
    }
    applyBuses();
    updateEar(deltaSeconds);
    tracePaths(deltaSeconds);
    updateReverb();
    updateAmbience(deltaSeconds);
    const AudioMixer& mixer = scene().services().audio().mixer();
    for (AudioSource* source : m_sources) {
        source->updateVoice(m_state->frame, pathOf(source->voice()), deltaSeconds, heldBus(source->bus()));
        if (AudioVoice* voice = source->voice()) {
            voice->setOutput(mixer.group(source->bus()), mixer.revision());
        }
    }
    for (State::OneShot& shot : m_state->oneShots) {
        placeVoice(
            *shot.voice,
            shot.spatial,
            shot.emitter,
            shot.volume,
            shot.pitch,
            m_state->frame,
            pathOf(shot.voice.get())
        );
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

AudioWorld* audioWorldOf(const Component& component)
{
    Scene* scene = component.owner() ? component.owner()->scene() : nullptr;

    return scene ? scene->system<AudioWorld>() : nullptr;
}

} // namespace yqlora
