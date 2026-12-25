#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/animation/TrackSampler.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <span>
#include <string>
#include <vector>

namespace yqlora {

class Component;
class Node;
class AnimationPose;
class Scene;
class TypeRegistry;

// Свойство, которое меняет дорожка: узла (component == 0) или его компонента.
struct AnimationTarget {
    NodeId node = 0;
    ComponentId component = 0;
    const Property* property = nullptr;

    bool operator==(const AnimationTarget&) const = default;
};

// Анимация, привязанная к дереву: дорожки - к свойствам узлов по путям от
// корня. Привязка держит ID, а не указатели, поэтому узел, ушедший из
// сцены, не ломает её: apply скажет, что нужна новая. Пути разбираются один
// раз здесь, а не каждый кадр. Ею играет AnimationPlayer и показывает
// анимацию предпросмотр редактора.
class YQLORA_API AnimationBinding {
public:
    AnimationBinding() = default;

    // Дорожки animation, чей узел, компонент и свойство нашлись от root и
    // тип совпал. Остальные пропускаются, причина каждой - в problems().
    AnimationBinding(const AnimationData& animation, const Node& root, const TypeRegistry& registry);

    // Пишет в свойства значения момента time. false, если цель какой-то
    // дорожки ушла из сцены: её пропустили, нужна новая привязка.
    bool apply(float time, const Scene& scene) const;

    // Значения момента time в позу pose, не в сцену: для смешивания.
    void sample(float time, AnimationPose& pose) const;

    // Привязанные свойства по порядку дорожек: что анимация меняет.
    std::vector<AnimationTarget> targets() const;

    // Почему дорожки не привязались: по строке на дорожку.
    std::span<const std::string> problems() const
    {
        return m_problems;
    }

private:
    struct Bound {
        AnimationTarget target;
        TrackSampler sampler;
    };

    std::vector<Bound> m_bound;
    std::vector<std::string> m_problems;
};

// Компонент дорожки или события на узле node: имя типа component, второй
// такой же - "Light3D#1". nullptr, если такого нет.
YQLORA_API Component* animatedComponent(const Node& node, std::string_view component, const TypeRegistry& registry);

// Вызывает событие event у компонента по пути от root. false с причиной
// в error, если узла, компонента или метода без аргументов нет.
YQLORA_API bool callAnimationEvent(
    const AnimationEvent& event,
    Node& root,
    const TypeRegistry& registry,
    std::string& error
);

} // namespace yqlora
