#include "yqlora/animation/AnimationPlayer.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace yqlora {

namespace {

// Больше проходов цикла за кадр события не вызывают: кадр в минуту у
// анимации в сотую секунды звал бы их тысячи раз. Время при этом верное.
constexpr int kMaxLoopPassesPerFrame = 16;

} // namespace

const AnimationData* AnimationPlayer::data(std::uint64_t& revision) const
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!scene || m_current.id == 0) {
        return nullptr;
    }
    const auto loaded = scene->services().resources().get<AnimationData>(m_current.id);
    revision = loaded.revision;

    return loaded.data;
}

float AnimationPlayer::length() const
{
    std::uint64_t revision = 0;
    const AnimationData* animation = data(revision);

    return animation ? animation->length : 0.0f;
}

Node* AnimationPlayer::rootNode() const
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (root.id != 0) {
        return scene ? scene->find(root) : nullptr;
    }

    return owner();
}

void AnimationPlayer::play(Ref<AnimationData> animation)
{
    m_current = animation;
    m_playing = animation.id != 0;
    m_paused = false;
    m_direction = 1.0f;
    m_binding.reset();
    m_reported.clear();
    m_time = speed < 0.0f ? length() : 0.0f;
    m_dirty = true;
}

void AnimationPlayer::stop()
{
    m_playing = false;
    m_paused = false;
    m_time = 0.0f;
    m_dirty = false;
}

void AnimationPlayer::pause()
{
    m_paused = m_playing;
}

void AnimationPlayer::resume()
{
    m_paused = false;
}

void AnimationPlayer::seek(float seconds)
{
    m_time = std::clamp(seconds, 0.0f, length());
    m_dirty = true;
}

void AnimationPlayer::onStart()
{
    if (autoplay.id != 0) {
        play(autoplay);
    }
}

void AnimationPlayer::bind(const AnimationData& animation)
{
    const Node* from = rootNode();
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!from || !scene) {
        m_binding.reset();

        return;
    }
    m_binding.emplace(animation, *from, scene->services().registry());
    for (const std::string& problem : m_binding->problems()) {
        if (m_reported.insert(problem).second) {
            log::warn("Animation track of '{}' is skipped: {}", owner()->name(), problem);
        }
    }
}

void AnimationPlayer::invalidateBinding()
{
    m_binding.reset();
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

void AnimationPlayer::finish()
{
    m_playing = false;
    onFinished.emit();
}

void AnimationPlayer::advance(float deltaSeconds)
{
    if (m_current.id == 0 || (!m_playing && !m_dirty)) {
        return;
    }
    std::uint64_t revision = 0;
    const AnimationData* animation = data(revision);
    if (!animation) {
        return;
    }
    // Новая ревизия ресурса (файл перечитан, анимация из кода изменена) -
    // заново привязывает дорожки и оставляет время.
    if (!m_binding || revision != m_boundRevision) {
        bind(*animation);
        m_boundRevision = revision;
    }
    const float length = animation->length;
    m_time = std::clamp(m_time, 0.0f, length);
    bool finished = false;
    if (m_playing && !m_paused) {
        float step = deltaSeconds * speed * m_direction;
        int passes = 0;
        while (step != 0.0f) {
            const bool forward = step > 0.0f;
            const float edge = forward ? length : 0.0f;
            const float distance = std::abs(edge - m_time);
            const bool reachesEdge = std::abs(step) >= distance;
            const float to = reachesEdge ? edge : m_time + step;
            const bool lastPass = ++passes > kMaxLoopPassesPerFrame;
            if (!lastPass) {
                fireEvents(*animation, m_time, to, reachesEdge && animation->loop == AnimationLoop::None);
            }
            if (!reachesEdge) {
                m_time = to;
                break;
            }
            step -= forward ? distance : -distance;
            if (animation->loop == AnimationLoop::None) {
                m_time = edge;
                finished = true;
                break;
            }
            if (animation->loop == AnimationLoop::Loop) {
                m_time = forward ? 0.0f : length;
                if (lastPass) {
                    // Дальше без событий: только время внутри цикла.
                    m_time = std::fmod(std::abs(step), length);
                    m_time = forward ? m_time : length - m_time;
                    break;
                }
            } else {
                m_time = edge;
                m_direction = -m_direction;
                step = -step;
                if (lastPass) {
                    break;
                }
            }
        }
    }
    if (m_binding && !m_binding->apply(m_time, *owner()->scene())) {
        // Цель ушла из сцены: в следующий раз привязка заново.
        m_binding.reset();
    }
    m_dirty = false;
    if (finished) {
        finish();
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
