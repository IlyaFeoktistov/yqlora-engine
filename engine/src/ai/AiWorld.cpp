#include "yqlora/ai/AiWorld.hpp"

#include "yqlora/ai/AiDebug.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/Perceivable.hpp"
#include "yqlora/ai/Perception.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace yqlora {

namespace {

// Шаг доли первого взгляда нового восприятия: как у тиков деревьев.
constexpr float kPhaseStep = 0.618034f;
constexpr float kPerceptionPeriod = 1.0f / kPerceptionRate;
// Сколько секунд шум виден на отладочной отрисовке.
constexpr float kNoiseShownSeconds = 1.5f;
// Отрезков на дугу конуса зрения.
constexpr int kConeSegments = 16;
constexpr DebugPen kConePen{.color = {0.3f, 0.8f, 1.0f, 1.0f}, .depthTest = true};
constexpr DebugPen kNoticingPen{.color = {1.0f, 0.85f, 0.2f, 1.0f}, .depthTest = false};
constexpr DebugPen kSeenPen{.color = {1.0f, 0.25f, 0.2f, 1.0f}, .depthTest = false};
constexpr DebugPen kMemoryPen{.color = {1.0f, 0.55f, 0.1f, 1.0f}, .depthTest = false};
constexpr DebugPen kNoisePen{.color = {0.7f, 0.5f, 1.0f, 1.0f}, .depthTest = true};
constexpr float kMemoryMarkRadius = 0.25f;

// node - сам ancestor или в его ветке.
bool inBranch(const Node* node, const Node& ancestor)
{
    for (; node; node = node->parent()) {
        if (node == &ancestor) {
            return true;
        }
    }

    return false;
}

} // namespace

AiWorld::AiWorld(Scene& scene)
    : SceneSystem(scene)
{
}

Attitude AiWorld::attitude(std::string_view from, std::string_view to) const
{
    return aiSettingsOf(scene().services()).attitude(from, to);
}

void AiWorld::add(Perception& perception)
{
    if (std::ranges::find(m_perceptions, &perception) != m_perceptions.end()) {
        return;
    }
    m_perceptions.push_back(&perception);
    perception.m_sinceUpdate = m_nextPhase * kPerceptionPeriod;
    m_nextPhase = std::fmod(m_nextPhase + kPhaseStep, 1.0f);
}

void AiWorld::remove(Perception& perception)
{
    std::erase(m_perceptions, &perception);
}

void AiWorld::add(Perceivable& target)
{
    if (std::ranges::find(m_targets, &target) == m_targets.end()) {
        m_targets.push_back(&target);
    }
}

void AiWorld::remove(Perceivable& target)
{
    std::erase(m_targets, &target);
}

void AiWorld::update(float deltaSeconds)
{
    m_time += deltaSeconds;
    // Копия: события восприятия могут включать и выключать компоненты.
    const std::vector<Perception*> perceptions = m_perceptions;
    for (Perception* perception : perceptions) {
        if (std::ranges::find(m_perceptions, perception) == m_perceptions.end() || !perception->activeAndEnabled()) {
            continue;
        }
        perception->m_sinceUpdate += deltaSeconds;
        if (perception->m_sinceUpdate < kPerceptionPeriod) {
            continue;
        }
        const float elapsed = perception->m_sinceUpdate;
        perception->m_sinceUpdate = std::fmod(perception->m_sinceUpdate, kPerceptionPeriod);
        look(*perception, elapsed);
    }
}

bool AiWorld::lineOfSight(const Perception& perception, const Vec3& from, const Vec3& to, NodeRef target) const
{
    PhysicsWorld* physics = scene().system<PhysicsWorld>();
    const Vec3 offset = to - from;
    const float distance = glm::length(offset);
    if (!physics || distance <= math::kEpsilon) {
        return true;
    }
    const QueryFilter filter{
        .mask = perception.sightMask,
        .includeTriggers = false,
        .ignore = {perception.owner()->id()}
    };
    const auto hit = physics->raycast(from, offset / distance, distance, filter);
    if (!hit) {
        return true;
    }
    // Луч упёрся в саму цель (её тело или его часть), а не в стену перед ней.
    const Node* targetNode = scene().find<Node>(target);

    return targetNode && inBranch(scene().find<Node>(hit->node), *targetNode);
}

void AiWorld::look(Perception& perception, float elapsed)
{
    const auto* self = dynamic_cast<const Node3D*>(perception.owner());
    if (!self) {
        return;
    }
    const Vec3 eye = self->toWorld(perception.eyeOffset);
    const Vec3 forward = self->worldForward();
    const float halfAngle = perception.sightAngle * 0.5f;
    // Цели, которых больше нет среди заметных (выключили, убрали), не видны.
    for (Perception::Memory& memory : perception.m_memory) {
        const bool listed = std::ranges::any_of(m_targets, [&](const Perceivable* target) {
            return target->owner() && target->owner()->id() == memory.node.id;
        });
        if (!listed && memory.visible) {
            memory.visible = false;
            memory.noticing = 0.0f;
            if (memory.noticed) {
                perception.onLost.emit(memory.node);
            }
        }
    }
    for (Perceivable* target : m_targets) {
        const auto* body = dynamic_cast<const Node3D*>(target->owner());
        if (!body || !target->activeAndEnabled() || inBranch(body, *self)) {
            continue;
        }
        const NodeRef ref{body->id()};
        const Vec3 aim = body->toWorld(target->aimOffset);
        const Vec3 offset = aim - eye;
        const float distance = glm::length(offset);
        const float angle = distance > math::kEpsilon
                                ? glm::degrees(std::acos(std::clamp(glm::dot(forward, offset / distance), -1.0f, 1.0f)))
                                : 0.0f;
        const bool visible = distance <= perception.sightRange && angle <= halfAngle
                             && lineOfSight(perception, eye, aim, ref);
        auto memory = std::ranges::find(perception.m_memory, ref, &Perception::Memory::node);
        if (visible && memory == perception.m_memory.end()) {
            perception.m_memory.push_back({.node = ref});
            memory = perception.m_memory.end() - 1;
        }
        if (memory == perception.m_memory.end()) {
            continue;
        }
        if (!visible) {
            memory->noticing = 0.0f;
            if (memory->visible) {
                memory->visible = false;
                if (memory->noticed) {
                    perception.onLost.emit(ref);
                }
            }
            continue;
        }
        memory->visible = true;
        // На краю поля зрения замечает дольше: время растёт с углом до kEdgeNoticeFactor раз.
        const float edge = halfAngle > 0.0f ? angle / halfAngle : 0.0f;
        const float notice = perception.noticeSeconds * (1.0f + (kEdgeNoticeFactor - 1.0f) * edge);
        memory->noticing = notice > 0.0f ? std::min(memory->noticing + elapsed / notice, 1.0f) : 1.0f;
        if (memory->noticing < 1.0f) {
            continue;
        }
        memory->lastPosition = body->worldPosition();
        memory->lastSeen = m_time;
        if (!memory->noticed) {
            memory->noticed = true;
            perception.onSeen.emit(ref);
        }
    }
    // Забывает то, что давно не видел; ещё не замеченное - сразу, как оно ушло.
    std::erase_if(perception.m_memory, [&](const Perception::Memory& memory) {
        return !memory.visible && (!memory.noticed || m_time - memory.lastSeen > perception.memorySeconds);
    });
    writeBlackboard(perception);
}

void AiWorld::writeBlackboard(Perception& perception) const
{
    auto* agent = perception.owner()->getComponent<BehaviorAgent>();
    if (!agent || (perception.targetKey.empty() && perception.lastKnownKey.empty())) {
        return;
    }
    const auto* self = dynamic_cast<const Node3D*>(perception.owner());
    NodeRef nearest;
    float nearestDistance = std::numeric_limits<float>::max();
    const Perception::Memory* latest = nullptr;
    for (const Perception::Memory& memory : perception.m_memory) {
        if (!memory.noticed || perception.attitudeTo(memory.node) != perception.targetAttitude) {
            continue;
        }
        if (!latest || memory.lastSeen > latest->lastSeen) {
            latest = &memory;
        }
        const float distance = glm::length(memory.lastPosition - self->worldPosition());
        if (memory.visible && distance < nearestDistance) {
            nearest = memory.node;
            nearestDistance = distance;
        }
    }
    Blackboard& blackboard = agent->blackboard();
    if (!perception.targetKey.empty()) {
        blackboard.set(perception.targetKey, nearest);
    }
    // Пишется, только пока цель видна: дерево, обыскав место, может стереть
    // его, и до новой встречи оно не вернётся.
    if (!perception.lastKnownKey.empty() && latest && latest->visible) {
        blackboard.set(perception.lastKnownKey, latest->lastPosition);
    }
}

void AiWorld::noise(const Vec3& position, float loudness, NodeRef source)
{
    std::erase_if(m_noises, [&](const HeardNoise& noise) {
        return m_time - noise.time > kNoiseShownSeconds;
    });
    m_noises.push_back({position, loudness, m_time});
    const std::vector<Perception*> perceptions = m_perceptions;
    for (Perception* perception : perceptions) {
        const auto* self = dynamic_cast<const Node3D*>(perception->owner());
        if (!self || !perception->activeAndEnabled() || (source.id != 0 && self->id() == source.id)) {
            continue;
        }
        const Vec3 ear = self->toWorld(perception->eyeOffset);
        const float distance = glm::length(position - ear);
        float heard = loudness;
        if (!lineOfSight(*perception, ear, position, source)) {
            heard *= perception->wallDamping;
        }
        if (heard < distance) {
            continue;
        }
        if (!perception->heardKey.empty()) {
            if (auto* agent = perception->owner()->getComponent<BehaviorAgent>()) {
                agent->blackboard().set(perception->heardKey, position);
            }
        }
        perception->onHeard.emit(position, source);
    }
}

void AiWorld::addDebugChannels(DebugChannels& channels) const
{
    for (const std::string_view channel : kAiDebugChannels) {
        channels.emplace(channel);
    }
}

void AiWorld::drawDebug(DebugLines& lines, const DebugRequest& request)
{
    const DebugChannels& channels = request.channels;
    if (!channels.contains(kPerceptionDebugChannel)) {
        return;
    }
    for (const Perception* perception : m_perceptions) {
        const auto* self = dynamic_cast<const Node3D*>(perception->owner());
        if (!self || !perception->activeAndEnabled()) {
            continue;
        }
        const Vec3 eye = self->toWorld(perception->eyeOffset);
        // Конус - в плоскости взгляда: края и дуга на дальности зрения.
        const float yaw = yawDegreesOf(self->worldForward());
        const float half = perception->sightAngle * 0.5f;
        const auto edge = [&](float degrees) {
            return eye + (lookRotationOf(yaw + degrees, 0.0f) * math::kWorldForward) * perception->sightRange;
        };
        lines.line(eye, edge(-half), kConePen);
        lines.line(eye, edge(half), kConePen);
        for (int i = 0; i < kConeSegments; ++i) {
            const float from = -half + perception->sightAngle * static_cast<float>(i) / kConeSegments;
            const float to = -half + perception->sightAngle * static_cast<float>(i + 1) / kConeSegments;
            lines.line(edge(from), edge(to), kConePen);
        }
        for (const Perception::Memory& memory : perception->m_memory) {
            const auto* body = scene().find<Node3D>(memory.node);
            if (memory.visible && body) {
                lines.line(eye, body->worldPosition(), memory.noticed ? kSeenPen : kNoticingPen);
            } else if (memory.noticed) {
                lines.sphere(memory.lastPosition, kMemoryMarkRadius, kMemoryPen);
            }
        }
    }
    const Quat flat = glm::angleAxis(glm::half_pi<float>(), Vec3(1.0f, 0.0f, 0.0f));
    for (const HeardNoise& noise : m_noises) {
        if (m_time - noise.time <= kNoiseShownSeconds) {
            lines.circle(noise.position, flat, noise.loudness, kNoisePen);
        }
    }
}

} // namespace yqlora
