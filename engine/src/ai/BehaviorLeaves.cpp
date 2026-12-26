#include "yqlora/ai/BehaviorLeaves.hpp"

#include "yqlora/ai/Blackboard.hpp"
#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/navigation/NavigationAgent.hpp"
#include "yqlora/navigation/NavigationWorld.hpp"
#include "yqlora/reflection/ComponentLookup.hpp"
#include "yqlora/reflection/ObjectAccess.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <sstream>
#include <vector>

namespace yqlora::behavior {

namespace {

NavigationAgent* agentOf(const BehaviorContext& context)
{
    return context.node.getComponent<NavigationAgent>();
}

Node3D* body(const BehaviorContext& context)
{
    return dynamic_cast<Node3D*>(&context.node);
}

Vec3 horizontal(const Vec3& vector)
{
    return {vector.x, 0.0f, vector.z};
}

// Итог листа, который отправил агента к цели: пока агент идёт - выполняется,
// дошёл - удача, застрял - неудача, и агент останавливается.
BehaviorStatus followAgent(NavigationAgent& agent)
{
    if (agent.isStuck()) {
        agent.stop();

        return BehaviorStatus::Failure;
    }

    return agent.isMoving() ? BehaviorStatus::Running : BehaviorStatus::Success;
}

// Проигрыватель узла или первый в его ветке: у персонажа он стоит на корне модели.
AnimationPlayer* playerOf(Node& node)
{
    if (auto* player = node.getComponent<AnimationPlayer>()) {
        return player;
    }
    for (const auto& child : node.children()) {
        if (auto* player = playerOf(*child)) {
            return player;
        }
    }

    return nullptr;
}

std::optional<float> parseFloat(std::string_view text)
{
    float result = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);

    return error == std::errc() && end == text.data() + text.size() ? std::optional(result) : std::nullopt;
}

// value по образцу типа sample; nullopt - текст не читается как такое значение.
std::optional<PropertyValue> parseAs(const PropertyValue& sample, const std::string& text)
{
    switch (propertyTypeOf(sample)) {
    case PropertyType::Bool:
        if (text == "true" || text == "1") {
            return PropertyValue(true);
        }
        if (text == "false" || text == "0") {
            return PropertyValue(false);
        }
        return std::nullopt;
    case PropertyType::Int: {
        int result = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), result);
        return error == std::errc() && end == text.data() + text.size() ? std::optional(PropertyValue(result))
                                                                        : std::nullopt;
    }
    case PropertyType::Float: {
        const auto number = parseFloat(text);
        return number ? std::optional(PropertyValue(*number)) : std::nullopt;
    }
    case PropertyType::String: return PropertyValue(text);
    case PropertyType::Vector3: {
        std::istringstream stream(text);
        Vec3 result{0.0f};
        if (!(stream >> result.x >> result.y >> result.z) || !(stream >> std::ws).eof()) {
            return std::nullopt;
        }
        return PropertyValue(result);
    }
    case PropertyType::Node: return text.empty() ? std::optional(PropertyValue(NodeRef{})) : std::nullopt;
    default: return std::nullopt;
    }
}

std::string describe(const PropertyValue& value)
{
    if (const auto* flag = std::get_if<bool>(&value)) {
        return *flag ? "true" : "false";
    }
    if (const auto* number = std::get_if<int>(&value)) {
        return std::to_string(*number);
    }
    if (const auto* number = std::get_if<float>(&value)) {
        return std::format("{}", *number);
    }
    if (const auto* text = std::get_if<std::string>(&value)) {
        return *text;
    }
    if (const auto* vector = std::get_if<Vec3>(&value)) {
        return std::format("{} {} {}", vector->x, vector->y, vector->z);
    }
    if (const auto* node = std::get_if<NodeRef>(&value)) {
        return node->id != 0 ? std::format("node {}", node->id) : "no node";
    }

    return {};
}

} // namespace

std::optional<Vec3> targetPosition(const BehaviorContext& context, std::string_view key)
{
    const auto value = context.blackboard.get(key);
    if (!value) {
        return std::nullopt;
    }
    if (const auto* point = std::get_if<Vec3>(&*value)) {
        return *point;
    }
    if (const auto* ref = std::get_if<NodeRef>(&*value)) {
        if (const auto* node = context.scene.find<Node3D>(*ref)) {
            return node->worldPosition();
        }
    }

    return std::nullopt;
}

void MoveTo::onStart(BehaviorContext& /*context*/)
{
    m_started = false;
}

BehaviorStatus MoveTo::tick(BehaviorContext& context)
{
    NavigationAgent* agent = agentOf(context);
    const auto goal = targetPosition(context, target);
    if (!agent || !goal) {
        return BehaviorStatus::Failure;
    }
    context.claim(kMovementResource);
    // Цель-узел ушла: путь заново, к тому месту, где она теперь.
    if (!m_started || glm::length(horizontal(*goal - agent->destination())) > repathDistance) {
        m_started = true;
        if (!agent->setDestination(*goal)) {
            return BehaviorStatus::Failure;
        }
    }

    return followAgent(*agent);
}

void MoveTo::onAbort(BehaviorContext& context)
{
    if (NavigationAgent* agent = agentOf(context)) {
        context.release(kMovementResource, [agent] {
            agent->stop();
        });
    }
}

void Flee::onStart(BehaviorContext& /*context*/)
{
    m_started = false;
}

BehaviorStatus Flee::tick(BehaviorContext& context)
{
    NavigationAgent* agent = agentOf(context);
    const Node3D* self = body(context);
    const auto threat = targetPosition(context, from);
    if (!agent || !self || !threat) {
        return BehaviorStatus::Failure;
    }
    context.claim(kMovementResource);
    if (m_started) {
        return followAgent(*agent);
    }
    const Vec3 away = horizontal(self->worldPosition() - *threat);
    const float already = glm::length(away);
    if (already >= distance) {
        return BehaviorStatus::Success;
    }
    // Угроза прямо в узле: уходить туда, куда он смотрит.
    const Vec3 direction = already > math::kEpsilon ? away / already : horizontal(self->worldForward());
    NavigationWorld* navigation = context.scene.system<NavigationWorld>();
    const auto point = navigation ? navigation->nearestPoint(*threat + direction * distance) : std::nullopt;
    if (!point || !agent->setDestination(*point)) {
        return BehaviorStatus::Failure;
    }
    m_started = true;

    return BehaviorStatus::Running;
}

void Flee::onAbort(BehaviorContext& context)
{
    if (NavigationAgent* agent = agentOf(context)) {
        context.release(kMovementResource, [agent] {
            agent->stop();
        });
    }
}

Wait::Wait()
    : m_random(std::random_device{}())
{
}

void Wait::onStart(BehaviorContext& context)
{
    float extra = 0.0f;
    if (randomSeconds > 0.0f) {
        extra = std::uniform_real_distribution<float>(0.0f, randomSeconds)(m_random);
    }
    m_until = context.time + seconds + extra;
}

BehaviorStatus Wait::tick(BehaviorContext& context)
{
    return context.time >= m_until ? BehaviorStatus::Success : BehaviorStatus::Running;
}

namespace {

// Сколько градусов повернуть узел вокруг вертикали, чтобы смотреть на goal;
// nullopt - цель прямо над или под узлом.
std::optional<float> turnTowards(const Node3D& self, const Vec3& goal)
{
    const Vec3 direction = horizontal(goal - self.worldPosition());
    if (glm::length(direction) <= math::kEpsilon) {
        return std::nullopt;
    }

    return math::wrapDegrees(yawDegreesOf(direction) - yawDegreesOf(self.worldForward()));
}

} // namespace

BehaviorStatus LookAt::tick(BehaviorContext& context)
{
    const Node3D* self = body(context);
    const auto goal = targetPosition(context, target);
    if (!self || !goal) {
        return BehaviorStatus::Failure;
    }
    const auto turn = turnTowards(*self, *goal);

    return !turn || std::abs(*turn) <= kLookAtToleranceDegrees ? BehaviorStatus::Success : BehaviorStatus::Running;
}

void LookAt::onFrame(BehaviorContext& context)
{
    Node3D* self = body(context);
    const auto goal = targetPosition(context, target);
    const auto turn = self && goal ? turnTowards(*self, *goal) : std::nullopt;
    if (!turn) {
        return;
    }
    const float limit = turnSpeed * context.deltaSeconds;
    const float step = std::clamp(*turn, -limit, limit);
    const Pose pose = poseOf(self->worldMatrix());
    const float yaw = yawDegreesOf(self->worldForward()) + step;
    self->setWorldMatrix(worldWithPose(self->worldMatrix(), {pose.position, lookRotationOf(yaw, 0.0f)}));
}

void PlayAnimation::onStart(BehaviorContext& context)
{
    m_played = false;
    AnimationPlayer* player = playerOf(context.node);
    if (!player) {
        return;
    }
    if (layer.empty()) {
        player->crossFade(animation, fade);
    } else if (!player->playLayer(layer, animation, fade)) {
        return;
    }
    m_played = true;
    const auto* data = context.scene.services().resources().get<AnimationData>(animation.id).data;
    const float length = data ? data->length : 0.0f;
    const float speed = std::max(std::abs(player->speed), math::kEpsilon);
    m_until = context.time + length / speed;
}

BehaviorStatus PlayAnimation::tick(BehaviorContext& context)
{
    if (!m_played) {
        return BehaviorStatus::Failure;
    }

    return !waitUntilDone || context.time >= m_until ? BehaviorStatus::Success : BehaviorStatus::Running;
}

void PlayAnimation::onAbort(BehaviorContext& context)
{
    AnimationPlayer* player = playerOf(context.node);
    if (player && !layer.empty()) {
        player->stopLayer(layer, fade);
    }
}

BehaviorStatus CallMethod::tick(BehaviorContext& context)
{
    const TypeRegistry& registry = context.scene.services().registry();
    std::vector<PropertyValue> arguments;
    if (!argument.empty()) {
        if (auto value = context.blackboard.get(argument)) {
            arguments.push_back(std::move(*value));
        }
    }
    MethodCallResult call;
    if (component.empty()) {
        call = callMethod(context.node, method, arguments, registry);
    } else if (Component* target = componentOfType(context.node, component, registry)) {
        call = callMethod(*target, method, arguments, registry);
    }
    if (!call.called) {
        if (!m_reported) {
            m_reported = true;
            log::warn(
                "CallMethod on '{}': no method '{}' of '{}' takes these arguments",
                context.node.name(),
                method,
                component.empty() ? std::string_view("the node") : std::string_view(component)
            );
        }

        return BehaviorStatus::Failure;
    }
    if (call.value && !result.empty()) {
        context.blackboard.set(result, *call.value);
    }
    const bool* answer = call.value ? std::get_if<bool>(&*call.value) : nullptr;

    return answer && !*answer ? BehaviorStatus::Failure : BehaviorStatus::Success;
}

BehaviorStatus SetValue::tick(BehaviorContext& context)
{
    const auto current = context.blackboard.get(key);
    if (!current) {
        return BehaviorStatus::Failure;
    }
    const auto next = copyFrom.empty() ? parseAs(*current, value) : context.blackboard.get(copyFrom);

    return next && context.blackboard.set(key, *next) ? BehaviorStatus::Success : BehaviorStatus::Failure;
}

BehaviorStatus Log::tick(BehaviorContext& context)
{
    std::string text = message;
    if (!key.empty()) {
        const auto value = context.blackboard.get(key);
        text += std::format(" ({} = {})", key, value ? describe(*value) : std::string("not declared"));
    }
    log::write(level, std::format("{}: {}", context.node.name(), text));

    return BehaviorStatus::Success;
}

} // namespace yqlora::behavior
