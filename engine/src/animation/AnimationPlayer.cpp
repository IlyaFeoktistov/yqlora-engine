#include "yqlora/animation/AnimationPlayer.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

namespace yqlora {

namespace {

// Больше проходов цикла за кадр события не вызывают: кадр в минуту у
// анимации в сотую секунды звал бы их тысячи раз. Время при этом верное.
constexpr int kMaxLoopPassesPerFrame = 16;
// Основной слой - первый, слои layers идут за ним.
constexpr std::size_t kBaseLayer = 0;
constexpr float kReferenceTime = 0.0f;

} // namespace

const AnimationData* AnimationPlayer::data(const Ref<AnimationData>& animation, std::uint64_t& revision) const
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!scene || animation.id == 0) {
        return nullptr;
    }
    const auto loaded = scene->services().resources().get<AnimationData>(animation.id);
    revision = loaded.revision;

    return loaded.data;
}

Node* AnimationPlayer::rootNode() const
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (root.id != 0) {
        return scene ? scene->find(root) : nullptr;
    }

    return owner();
}

AnimationPlayer::LayerState& AnimationPlayer::layerState(std::size_t index)
{
    if (m_layers.size() < layers.size() + 1) {
        m_layers.resize(layers.size() + 1);
    }

    return m_layers[index];
}

std::optional<std::size_t> AnimationPlayer::layerIndex(std::string_view name) const
{
    const auto found = std::ranges::find(layers, name, &AnimationLayer::name);

    return found != layers.end() ? std::optional(static_cast<std::size_t>(found - layers.begin()) + 1) : std::nullopt;
}

AnimationPlayer::State* AnimationPlayer::newest(std::size_t layer)
{
    return layer < m_layers.size() && !m_layers[layer].states.empty() ? &m_layers[layer].states.back() : nullptr;
}

const AnimationPlayer::State* AnimationPlayer::newest(std::size_t layer) const
{
    return layer < m_layers.size() && !m_layers[layer].states.empty() ? &m_layers[layer].states.back() : nullptr;
}

void AnimationPlayer::start(std::size_t layer, Ref<AnimationData> animation, float seconds)
{
    LayerState& target = layerState(layer);
    if (seconds > 0.0f) {
        // Прежние теряют вес за то же время, за какое новая его набирает.
        for (State& state : target.states) {
            state.fade = -state.weight / seconds;
        }
    } else {
        target.states.clear();
    }
    if (animation.id == 0) {
        return;
    }
    std::uint64_t revision = 0;
    const AnimationData* loaded = data(animation, revision);
    State state;
    state.animation = animation;
    state.time = speed < 0.0f && loaded ? loaded->length : 0.0f;
    state.weight = seconds > 0.0f ? 0.0f : 1.0f;
    state.fade = seconds > 0.0f ? 1.0f / seconds : 0.0f;
    target.states.push_back(std::move(state));
    target.paused = false;
    target.dirty = true;
    m_reported.clear();
}

void AnimationPlayer::play(Ref<AnimationData> animation)
{
    start(kBaseLayer, animation, 0.0f);
}

void AnimationPlayer::crossFade(Ref<AnimationData> animation, float seconds)
{
    start(kBaseLayer, animation, std::max(seconds, 0.0f));
}

void AnimationPlayer::stop()
{
    LayerState& base = layerState(kBaseLayer);
    if (base.states.empty()) {
        return;
    }
    base.states.erase(base.states.begin(), base.states.end() - 1);
    base.states.back().playing = false;
    base.states.back().time = 0.0f;
    base.states.back().weight = 1.0f;
    base.states.back().fade = 0.0f;
    base.paused = false;
    base.dirty = false;
}

void AnimationPlayer::pause()
{
    layerState(kBaseLayer).paused = isPlaying();
}

void AnimationPlayer::resume()
{
    layerState(kBaseLayer).paused = false;
}

void AnimationPlayer::seek(float seconds)
{
    if (State* state = newest(kBaseLayer)) {
        state->time = std::clamp(seconds, 0.0f, length());
        layerState(kBaseLayer).dirty = true;
    }
}

bool AnimationPlayer::playLayer(std::string_view layer, Ref<AnimationData> animation, float seconds)
{
    const auto index = layerIndex(layer);
    if (!index) {
        return false;
    }
    start(*index, animation, std::max(seconds, 0.0f));

    return true;
}

bool AnimationPlayer::stopLayer(std::string_view layer, float seconds)
{
    const auto index = layerIndex(layer);
    if (!index) {
        return false;
    }
    start(*index, {}, std::max(seconds, 0.0f));

    return true;
}

bool AnimationPlayer::setLayerWeight(std::string_view layer, float weight)
{
    const auto index = layerIndex(layer);
    if (!index) {
        return false;
    }
    layers[*index - 1].weight = std::clamp(weight, 0.0f, 1.0f);

    return true;
}

float AnimationPlayer::time() const
{
    const State* state = newest(kBaseLayer);

    return state ? state->time : 0.0f;
}

bool AnimationPlayer::isPlaying() const
{
    const State* state = newest(kBaseLayer);

    return state && state->playing && !m_layers[kBaseLayer].paused;
}

bool AnimationPlayer::isPaused() const
{
    return !m_layers.empty() && m_layers[kBaseLayer].paused;
}

Ref<AnimationData> AnimationPlayer::current() const
{
    const State* state = newest(kBaseLayer);

    return state ? state->animation : Ref<AnimationData>{};
}

float AnimationPlayer::length() const
{
    std::uint64_t revision = 0;
    const AnimationData* animation = data(current(), revision);

    return animation ? animation->length : 0.0f;
}

float AnimationPlayer::length(const Ref<AnimationData>& animation) const
{
    std::uint64_t revision = 0;
    const AnimationData* found = data(animation, revision);

    return found ? found->length : 0.0f;
}

void AnimationPlayer::onStart()
{
    if (autoplay.id != 0) {
        play(autoplay);
    }
    for (std::size_t i = 0; i < layers.size(); ++i) {
        if (layers[i].animation.id != 0) {
            start(i + 1, layers[i].animation, 0.0f);
        }
    }
}

void AnimationPlayer::bind(State& state, const AnimationData& animation)
{
    const Node* from = rootNode();
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    state.binding.reset();
    state.reference.clear();
    if (!from || !scene) {
        return;
    }
    state.binding.emplace(animation, *from, scene->services().registry());
    state.binding->sample(kReferenceTime, state.reference);
    for (const std::string& problem : state.binding->problems()) {
        if (m_reported.insert(problem).second) {
            log::warn("Animation track of '{}' is skipped: {}", owner()->name(), problem);
        }
    }
}

void AnimationPlayer::invalidateBinding()
{
    for (LayerState& layer : m_layers) {
        for (State& state : layer.states) {
            state.binding.reset();
        }
    }
}

void AnimationPlayer::fireEvents(const AnimationData& animation, float from, float to, bool inclusiveEnd)
{
    Node* start = rootNode();
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!start || !scene || animation.events.empty()) {
        return;
    }
    const bool forward = to >= from;
    const float low = std::min(from, to);
    const float high = std::max(from, to);
    // Вперёд - [from, to), назад - (to, from]; конец без цикла - включительно.
    const auto inside = [&](float time) {
        if (forward) {
            return time >= low && (time < high || (inclusiveEnd && time == high));
        }

        return time <= high && (time > low || (inclusiveEnd && time == low));
    };
    std::vector<const AnimationEvent*> due;
    for (const AnimationEvent& event : animation.events) {
        if (inside(event.time)) {
            due.push_back(&event);
        }
    }
    if (!forward) {
        std::ranges::reverse(due);
    }
    for (const AnimationEvent* event : due) {
        std::string error;
        if (!callAnimationEvent(*event, *start, scene->services().registry(), error)
            && m_reported.insert(event->method + ": " + error).second) {
            log::warn("Animation event '{}' of '{}' is not called: {}", event->method, owner()->name(), error);
        }
    }
}

bool AnimationPlayer::step(State& state, const AnimationData& animation, float deltaSeconds, bool events)
{
    const float length = animation.length;
    state.time = std::clamp(state.time, 0.0f, length);
    float step = deltaSeconds * speed * state.direction;
    int passes = 0;
    while (step != 0.0f) {
        const bool forward = step > 0.0f;
        const float edge = forward ? length : 0.0f;
        const float distance = std::abs(edge - state.time);
        const bool reachesEdge = std::abs(step) >= distance;
        const float to = reachesEdge ? edge : state.time + step;
        const bool lastPass = ++passes > kMaxLoopPassesPerFrame;
        if (events && !lastPass) {
            fireEvents(animation, state.time, to, reachesEdge && animation.loop == AnimationLoop::None);
        }
        if (!reachesEdge) {
            state.time = to;

            return false;
        }
        step -= forward ? distance : -distance;
        if (animation.loop == AnimationLoop::None) {
            state.time = edge;

            return true;
        }
        if (animation.loop == AnimationLoop::Loop) {
            state.time = forward ? 0.0f : length;
            if (lastPass) {
                // Дальше без событий: только время внутри цикла.
                state.time = std::fmod(std::abs(step), length);
                state.time = forward ? state.time : length - state.time;

                return false;
            }
        } else {
            state.time = edge;
            state.direction = -state.direction;
            step = -step;
            if (lastPass) {
                return false;
            }
        }
    }

    return false;
}

bool AnimationPlayer::layerPose(std::size_t layer, AnimationPose& pose, bool& lost)
{
    const Scene& scene = *owner()->scene();
    pose.clear();
    // Средневзвешенное состояний слоя по каждой цели: смесь по накопленному
    // весу даёт тот же итог, что сумма значений с весами, делённая на сумму.
    struct Mix {
        AnimationTarget target;
        PropertyValue value;
        float weight = 0.0f;
    };
    std::map<std::tuple<NodeId, ComponentId, const Property*>, Mix> mixes;
    AnimationPose sampled;
    for (const State& state : m_layers[layer].states) {
        if (!state.binding || state.weight <= 0.0f) {
            continue;
        }
        sampled.clear();
        state.binding->sample(state.time, sampled);
        sampled.forEach([&](const AnimationTarget& target, const PropertyValue& value) {
            Mix& mix = mixes[{target.node, target.component, target.property}];
            if (mix.weight <= 0.0f) {
                mix = {target, value, state.weight};

                return;
            }
            mix.weight += state.weight;
            mix.value = blendValue(mix.value, value, state.weight / mix.weight, *target.property);
        });
    }
    // Слой весит меньше единицы (весь проявляется или гаснет): остаток - то,
    // что сейчас в сцене под ним.
    for (const auto& [key, mix] : mixes) {
        if (mix.weight >= 1.0f) {
            pose.set(mix.target, mix.value);
            continue;
        }
        const std::optional<PropertyValue> below = readTarget(mix.target, scene);
        if (!below) {
            lost = true;
            continue;
        }
        pose.set(mix.target, blendValue(*below, mix.value, mix.weight, *mix.target.property));
    }

    return !pose.empty();
}

bool AnimationPlayer::masked(const AnimationLayer& layer, const AnimationTarget& target) const
{
    if (layer.mask.empty()) {
        return true;
    }
    const Scene* scene = owner()->scene();
    for (const Node* node = scene->find(target.node); node; node = node->parent()) {
        if (std::ranges::any_of(layer.mask, [&](const NodeRef& ref) {
                return ref.id == node->id();
            })) {
            return true;
        }
    }

    return false;
}

void AnimationPlayer::advance(float deltaSeconds)
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    layerState(kBaseLayer);
    const bool anything = std::ranges::any_of(m_layers, [](const LayerState& layer) {
        return layer.dirty || std::ranges::any_of(layer.states, [](const State& state) {
                   return state.playing || state.fade != 0.0f;
               });
    });
    if (!scene || !anything) {
        return;
    }
    bool finished = false;
    for (std::size_t l = 0; l < m_layers.size(); ++l) {
        LayerState& layer = m_layers[l];
        for (std::size_t s = 0; s < layer.states.size(); ++s) {
            State& state = layer.states[s];
            std::uint64_t revision = 0;
            const AnimationData* animation = data(state.animation, revision);
            if (!animation) {
                continue;
            }
            // Новая ревизия ресурса (файл перечитан, анимация из кода
            // изменена) - привязка заново, время остаётся.
            if (!state.binding || revision != state.boundRevision) {
                bind(state, *animation);
                state.boundRevision = revision;
            }
            state.weight = std::clamp(state.weight + state.fade * deltaSeconds, 0.0f, 1.0f);
            if (state.fade > 0.0f && state.weight >= 1.0f) {
                state.fade = 0.0f;
            }
            const bool latest = s + 1 == layer.states.size();
            if (state.playing && !layer.paused && step(state, *animation, deltaSeconds, latest)) {
                state.playing = false;
                finished = finished || (l == kBaseLayer && latest);
            }
        }
        // Затухшие уходят.
        std::erase_if(layer.states, [](const State& state) {
            return state.fade < 0.0f && state.weight <= 0.0f;
        });
    }

    // Основной слой, затем слои поверх него по порядку.
    bool lost = false;
    AnimationPose result;
    layerPose(kBaseLayer, result, lost);
    AnimationPose top;
    for (std::size_t l = 1; l < m_layers.size() && l <= layers.size(); ++l) {
        const AnimationLayer& settings = layers[l - 1];
        const State* latest = newest(l);
        if (settings.weight <= 0.0f || !latest || !layerPose(l, top, lost)) {
            continue;
        }
        top.forEach([&](const AnimationTarget& target, const PropertyValue& value) {
            if (!masked(settings, target)) {
                return;
            }
            const PropertyValue* below = result.find(target);
            const std::optional<PropertyValue> base = below ? std::optional(*below) : readTarget(target, *scene);
            if (!base) {
                return;
            }
            if (settings.blend == AnimationBlend::Additive) {
                const PropertyValue* reference = latest->reference.find(target);
                result.set(
                    target,
                    reference ? addValue(*base, value, *reference, settings.weight, *target.property) : *base
                );
            } else {
                result.set(target, blendValue(*base, value, settings.weight, *target.property));
            }
        });
    }
    if (!result.write(*scene) || lost) {
        // Цель ушла из сцены: в следующий раз привязка заново.
        invalidateBinding();
    }
    for (LayerState& layer : m_layers) {
        layer.dirty = false;
    }
    if (finished) {
        onFinished.emit();
    }
}

void AnimationSystem::update(float deltaSeconds)
{
    // Копия: события анимаций и onFinished могут создавать и удалять компоненты.
    const auto players = scene().components<AnimationPlayer>();
    const std::vector<AnimationPlayer*> list(players.begin(), players.end());
    const float unscaled = scene().time().unscaledDelta();
    for (AnimationPlayer* player : list) {
        if (player->activeAndEnabled()) {
            player->advance(player->unscaled ? unscaled : deltaSeconds);
        }
    }
}

void AnimationSystem::onBranchChanged(Node& /*node*/)
{
    // Узел перенесли, включили или выключили: пути могли начать вести в
    // другие места.
    for (AnimationPlayer* player : scene().components<AnimationPlayer>()) {
        player->invalidateBinding();
    }
}

Ref<AnimationData> addRuntimeAnimation(const EngineServices& services, AnimationData animation)
{
    return {services.resources().addRuntime(sanitized(std::move(animation)))};
}

bool updateRuntimeAnimation(const EngineServices& services, Ref<AnimationData> id, AnimationData animation)
{
    return services.resources().updateRuntime(id.id, sanitized(std::move(animation)));
}

bool removeRuntimeAnimation(const EngineServices& services, Ref<AnimationData> id)
{
    return services.resources().removeRuntime(id.id);
}

} // namespace yqlora
