#include "yqlora/animation/AnimationPose.hpp"

#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/gtc/quaternion.hpp>

namespace yqlora {

namespace {

constexpr float kHalfway = 0.5f;

bool quaternionOf(const Property& property, const PropertyValue& value)
{
    return property.hint() == PropertyHint::Quaternion && std::holds_alternative<Vec4>(value);
}

Quat toQuat(const Vec4& value)
{
    return glm::normalize(Quat(value.w, value.x, value.y, value.z));
}

Vec4 fromQuat(const Quat& value)
{
    return {value.x, value.y, value.z, value.w};
}

} // namespace

void AnimationPose::set(const AnimationTarget& target, PropertyValue value)
{
    m_values[{target.node, target.component, target.property}] = {target, std::move(value)};
}

const PropertyValue* AnimationPose::find(const AnimationTarget& target) const
{
    const auto found = m_values.find({target.node, target.component, target.property});

    return found != m_values.end() ? &found->second.second : nullptr;
}

bool AnimationPose::write(const Scene& scene) const
{
    bool allFound = true;
    for (const auto& [key, entry] : m_values) {
        const AnimationTarget& target = entry.first;
        if (target.component == 0) {
            if (Node* node = scene.find(target.node)) {
                target.property->set(*node, entry.second);
            } else {
                allFound = false;
            }
        } else if (Component* component = scene.find(ComponentRef<>{target.node, target.component})) {
            target.property->set(*component, entry.second);
        } else {
            allFound = false;
        }
    }

    return allFound;
}

std::optional<PropertyValue> readTarget(const AnimationTarget& target, const Scene& scene)
{
    if (target.component == 0) {
        const Node* node = scene.find(target.node);

        return node ? std::optional(target.property->get(*node)) : std::nullopt;
    }
    const Component* component = scene.find(ComponentRef<>{target.node, target.component});

    return component ? std::optional(target.property->get(*component)) : std::nullopt;
}

PropertyValue blendValue(const PropertyValue& a, const PropertyValue& b, float t, const Property& property)
{
    if (a.index() != b.index()) {
        return t < kHalfway ? a : b;
    }
    if (quaternionOf(property, a)) {
        return fromQuat(glm::slerp(toQuat(std::get<Vec4>(a)), toQuat(std::get<Vec4>(b)), t));
    }
    if (isInterpolated(propertyTypeOf(a))) {
        return animatedValue(propertyTypeOf(a), glm::mix(animatedComponents(a), animatedComponents(b), t));
    }

    return t < kHalfway ? a : b;
}

PropertyValue addValue(
    const PropertyValue& base,
    const PropertyValue& value,
    const PropertyValue& reference,
    float weight,
    const Property& property
)
{
    if (base.index() != value.index() || value.index() != reference.index()) {
        return base;
    }
    if (quaternionOf(property, base)) {
        const Quat delta = toQuat(std::get<Vec4>(value)) * glm::inverse(toQuat(std::get<Vec4>(reference)));
        const Quat part = glm::slerp(Quat(1.0f, 0.0f, 0.0f, 0.0f), delta, weight);

        return fromQuat(glm::normalize(part * toQuat(std::get<Vec4>(base))));
    }
    if (isInterpolated(propertyTypeOf(base))) {
        const Vec4 sum = animatedComponents(base)
                         + (animatedComponents(value) - animatedComponents(reference)) * weight;

        return animatedValue(propertyTypeOf(base), sum);
    }

    return base;
}

} // namespace yqlora
