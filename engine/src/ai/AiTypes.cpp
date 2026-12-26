#include "yqlora/ai/AiTypes.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/BehaviorNodes.hpp"
#include "yqlora/ai/BehaviorSystem.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <string>

namespace yqlora {

namespace {

constexpr float kMinNodeSeconds = 0.0f;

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

    registry.registerSystem<BehaviorSystem>();
    registry.registerComponent<BehaviorAgent>()
        .category(std::string(categories::kAi))
        .property("tree", &BehaviorAgent::tree)
        .property("tickRate", &BehaviorAgent::tickRate)
        .range(kMinBehaviorTickRate, kMaxBehaviorTickRate)
        .property("loop", &BehaviorAgent::loop)
        .event("onTreeFinished", &BehaviorAgent::onTreeFinished, {"success"})
        .method("restart", &BehaviorAgent::restart)
        .method("setPaused", &BehaviorAgent::setPaused, {{"paused"}})
        .method("paused", &BehaviorAgent::paused);
}

} // namespace yqlora
