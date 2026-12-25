#include "yqlora/animation/AnimationBinding.hpp"

#include "yqlora/animation/AnimationPose.hpp"
#include "yqlora/reflection/ComponentLookup.hpp"
#include "yqlora/reflection/ObjectAccess.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <charconv>
#include <format>
#include <utility>

namespace yqlora {

namespace {

// Отделяет номер компонента: "Light3D#1" - тип Light3D, второй такой же.
constexpr char kComponentIndexMark = '#';

// Как дорожка называется в сообщениях: "Body/Arm Transform3D.rotation".
std::string trackName(const AnimationTrack& track)
{
    const std::string node = track.node.empty() ? "(root)" : track.node;
    if (track.component.empty()) {
        return std::format("{} {}", node, track.property);
    }

    return std::format("{} {}.{}", node, track.component, track.property);
}

} // namespace

Component* animatedComponent(const Node& node, std::string_view component, const TypeRegistry& registry)
{
    std::string_view type = component;
    std::size_t index = 0;
    if (const auto mark = component.rfind(kComponentIndexMark); mark != std::string_view::npos) {
        type = component.substr(0, mark);
        const std::string_view digits = component.substr(mark + 1);
        const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), index);
        if (error != std::errc{} || end != digits.data() + digits.size()) {
            return nullptr;
        }
    }
    const std::vector<Component*> found = componentsOfType(node, type, registry);

    return index < found.size() ? found[index] : nullptr;
}

AnimationBinding::AnimationBinding(const AnimationData& animation, const Node& root, const TypeRegistry& registry)
{
    for (const AnimationTrack& track : animation.tracks) {
        if (!track.unknownSource.empty()) {
            continue;
        }
        const auto skip = [&](std::string_view reason) {
            m_problems.push_back(std::format("{}: {}", trackName(track), reason));
        };
        const Node* node = root.find(track.node);
        if (!node) {
            skip("no such node");
            continue;
        }
        AnimationTarget target{.node = node->id()};
        if (track.component.empty()) {
            target.property = findProperty(*node, track.property, registry);
        } else {
            const Component* component = animatedComponent(*node, track.component, registry);
            if (!component) {
                skip("no such component");
                continue;
            }
            target.component = component->id();
            target.property = findProperty(*component, track.property, registry);
        }
        if (!target.property) {
            skip("no such property");
            continue;
        }
        const NodePathResolver resolveNode = [&](std::string_view path) {
            const Node* found = root.find(path);

            return NodeRef{found ? found->id() : NodeId{0}};
        };
        std::string error;
        auto sampler = TrackSampler::make(track, *target.property, resolveNode, error);
        if (!sampler) {
            skip(error);
            continue;
        }
        m_bound.push_back({target, std::move(*sampler)});
    }
}

bool AnimationBinding::apply(float time, const Scene& scene) const
{
    bool allFound = true;
    for (const Bound& bound : m_bound) {
        const AnimationTarget& target = bound.target;
        if (target.component == 0) {
            if (Node* node = scene.find(target.node)) {
                target.property->set(*node, bound.sampler.sample(time));
            } else {
                allFound = false;
            }
        } else if (Component* component = scene.find(ComponentRef<>{target.node, target.component})) {
            target.property->set(*component, bound.sampler.sample(time));
        } else {
            allFound = false;
        }
    }

    return allFound;
}

void AnimationBinding::sample(float time, AnimationPose& pose) const
{
    for (const Bound& bound : m_bound) {
        pose.set(bound.target, bound.sampler.sample(time));
    }
}

std::vector<AnimationTarget> AnimationBinding::targets() const
{
    std::vector<AnimationTarget> result;
    result.reserve(m_bound.size());
    for (const Bound& bound : m_bound) {
        result.push_back(bound.target);
    }

    return result;
}

bool callAnimationEvent(const AnimationEvent& event, Node& root, const TypeRegistry& registry, std::string& error)
{
    Node* node = root.find(event.node);
    if (!node) {
        error = std::format("no node '{}'", event.node);

        return false;
    }
    MethodCallResult result;
    if (event.component.empty()) {
        result = callMethod(*node, event.method, {}, registry);
    } else {
        Component* component = animatedComponent(*node, event.component, registry);
        if (!component) {
            error = std::format("no component '{}' on '{}'", event.component, node->name());

            return false;
        }
        result = callMethod(*component, event.method, {}, registry);
    }
    if (!result.called) {
        error = std::format("no method '{}' without arguments", event.method);
    }

    return result.called;
}

} // namespace yqlora
