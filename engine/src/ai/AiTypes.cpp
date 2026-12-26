#include "yqlora/ai/AiTypes.hpp"

#include "yqlora/ai/AiSettings.hpp"
#include "yqlora/ai/AiWorld.hpp"
#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/BehaviorLeaves.hpp"
#include "yqlora/ai/BehaviorNodes.hpp"
#include "yqlora/ai/BehaviorSystem.hpp"
#include "yqlora/ai/Perceivable.hpp"
#include "yqlora/ai/Perception.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <string>

namespace yqlora {

namespace {

constexpr float kMinNodeSeconds = 0.0f;
constexpr float kFullTurnDegrees = 360.0f;

} // namespace

void registerAiTypes(TypeRegistry& registry)
{
    registry.registerBehaviorNode<BehaviorNode>();
    registry.registerBehaviorNode<BehaviorLeaf>().category(std::string(categories::kBehaviorLeaves));
    registry.registerBehaviorNode<BehaviorDecorator>().category(std::string(categories::kBehaviorDecorators));
    registry.registerBehaviorNode<BehaviorComposite>().category(std::string(categories::kBehaviorComposites));

    registry.registerBehaviorNode<behavior::Sequence>();
    registry.registerBehaviorNode<behavior::Selector>();
    registry.registerBehaviorNode<behavior::Parallel>().property("succeedWhen", &behavior::Parallel::succeedWhen);
    registry.registerBehaviorNode<behavior::RandomSelector>();

    registry.registerBehaviorNode<behavior::Invert>();
    registry.registerBehaviorNode<behavior::Repeat>().property("count", &behavior::Repeat::count).min(0.0f);
    registry.registerBehaviorNode<behavior::Cooldown>()
        .property("seconds", &behavior::Cooldown::seconds)
        .min(kMinNodeSeconds);
    registry.registerBehaviorNode<behavior::TimeLimit>()
        .property("seconds", &behavior::TimeLimit::seconds)
        .min(kMinNodeSeconds);
    registry.registerBehaviorNode<behavior::Condition>()
        .property("key", &behavior::Condition::key, PropertyHint::BlackboardKey)
        .property("test", &behavior::Condition::test)
        .property("value", &behavior::Condition::value)
        .shownWhen("test", {"Equal", "NotEqual", "Greater", "Less"});

    registry.registerBehaviorNode<behavior::MoveTo>()
        .property("target", &behavior::MoveTo::target, PropertyHint::BlackboardKey)
        .property("repathDistance", &behavior::MoveTo::repathDistance)
        .min(0.0f);
    registry.registerBehaviorNode<behavior::Flee>()
        .property("from", &behavior::Flee::from, PropertyHint::BlackboardKey)
        .property("distance", &behavior::Flee::distance)
        .min(0.0f);
    registry.registerBehaviorNode<behavior::Wait>()
        .property("seconds", &behavior::Wait::seconds)
        .min(kMinNodeSeconds)
        .property("randomSeconds", &behavior::Wait::randomSeconds)
        .min(kMinNodeSeconds);
    registry.registerBehaviorNode<behavior::LookAt>()
        .property("target", &behavior::LookAt::target, PropertyHint::BlackboardKey)
        .property("turnSpeed", &behavior::LookAt::turnSpeed)
        .min(0.0f);
    registry.registerBehaviorNode<behavior::PlayAnimation>()
        .property("animation", &behavior::PlayAnimation::animation)
        .property("layer", &behavior::PlayAnimation::layer)
        .property("fade", &behavior::PlayAnimation::fade)
        .min(0.0f)
        .property("waitUntilDone", &behavior::PlayAnimation::waitUntilDone);
    registry.registerBehaviorNode<behavior::CallMethod>()
        .property("component", &behavior::CallMethod::component, PropertyHint::ComponentType)
        .property("method", &behavior::CallMethod::method)
        .property("argument", &behavior::CallMethod::argument, PropertyHint::BlackboardKey)
        .property("result", &behavior::CallMethod::result, PropertyHint::BlackboardKey);
    registry.registerBehaviorNode<behavior::SetValue>()
        .property("key", &behavior::SetValue::key, PropertyHint::BlackboardKey)
        .property("value", &behavior::SetValue::value)
        .property("copyFrom", &behavior::SetValue::copyFrom, PropertyHint::BlackboardKey);
    registry.registerBehaviorNode<behavior::Log>()
        .property("message", &behavior::Log::message)
        .property("key", &behavior::Log::key, PropertyHint::BlackboardKey)
        .property("level", &behavior::Log::level);

    registry.registerSystem<BehaviorSystem>();
    registry.registerComponent<BehaviorAgent>()
        .category(std::string(categories::kAi))
        .guide(std::string(guides::kEnemyAi))
        .property("tree", &BehaviorAgent::tree)
        .property("tickRate", &BehaviorAgent::tickRate)
        .range(kMinBehaviorTickRate, kMaxBehaviorTickRate)
        .property("loop", &BehaviorAgent::loop)
        .event("onTreeFinished", &BehaviorAgent::onTreeFinished, {"success"})
        .method("restart", &BehaviorAgent::restart)
        .method("setPaused", &BehaviorAgent::setPaused, {{"paused"}})
        .method("paused", &BehaviorAgent::paused);

    registry.registerSettings<AiSettings>("ai")
        .property("factions", &AiSettings::factions)
        .property("attitudes", &AiSettings::attitudes, PropertyHint::FactionMatrix);
    registry.registerSystem<AiWorld>();
    registry.registerComponent<Perceivable>()
        .category(std::string(categories::kAi))
        .guide(std::string(guides::kEnemyAi))
        .requiresNode<Node3D>()
        .property("faction", &Perceivable::faction, PropertyHint::FactionName)
        .property("aimOffset", &Perceivable::aimOffset);
    registry.registerComponent<Perception>()
        .category(std::string(categories::kAi))
        .guide(std::string(guides::kEnemyAi))
        .requiresNode<Node3D>()
        .property("faction", &Perception::faction, PropertyHint::FactionName)
        .property("sightRange", &Perception::sightRange)
        .min(0.0f)
        .property("sightAngle", &Perception::sightAngle, PropertyHint::Angle)
        .range(0.0f, kFullTurnDegrees)
        .property("eyeOffset", &Perception::eyeOffset)
        .property("sightMask", &Perception::sightMask, PropertyHint::Layers)
        .property("noticeSeconds", &Perception::noticeSeconds)
        .min(0.0f)
        .property("wallDamping", &Perception::wallDamping)
        .range(0.0f, 1.0f)
        .property("memorySeconds", &Perception::memorySeconds)
        .min(0.0f)
        .property("targetAttitude", &Perception::targetAttitude)
        .property("targetKey", &Perception::targetKey)
        .property("lastKnownKey", &Perception::lastKnownKey)
        .property("heardKey", &Perception::heardKey)
        .event("onSeen", &Perception::onSeen, {"target"})
        .event("onLost", &Perception::onLost, {"target"})
        .event("onHeard", &Perception::onHeard, {"position", "source"})
        .method("visibleTargets", &Perception::visibleTargets)
        .method("canSee", &Perception::canSee, {{"target"}})
        .method("remembers", &Perception::remembers, {{"target"}})
        .method("lastKnownPosition", &Perception::lastKnownPosition, {{"target"}})
        .method("attitudeTo", &Perception::attitudeTo, {{"target"}})
        .method("forget", &Perception::forget, {{"target"}});
}

} // namespace yqlora
