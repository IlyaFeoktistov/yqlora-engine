#include "yqlora/animation/Animation.hpp"

#include <algorithm>
#include <type_traits>
#include <variant>

namespace yqlora {

bool isAnimatable(PropertyType type)
{
    switch (type) {
    case PropertyType::Component:
    case PropertyType::List:
    case PropertyType::Record: return false;
    default: return true;
    }
}

bool isInterpolated(PropertyType type)
{
    return interpolatedComponents(type) > 0;
}

int interpolatedComponents(PropertyType type)
{
    switch (type) {
    case PropertyType::Float: return 1;
    case PropertyType::Vector2: return 2;
    case PropertyType::Vector3: return 3;
    case PropertyType::Vector4: return 4;
    default: return 0;
    }
}

PropertyType keyValueType(PropertyType trackType)
{
    switch (trackType) {
    case PropertyType::Enum:
    case PropertyType::Node: return PropertyType::String;
    default: return trackType;
    }
}

void sortKeys(AnimationTrack& track)
{
    std::ranges::stable_sort(track.keys, {}, &AnimationKey::time);
}

AnimationData sanitized(AnimationData animation)
{
    animation.length = std::max(animation.length, kMinAnimationLength);
    for (AnimationTrack& track : animation.tracks) {
        sortKeys(track);
    }
    std::ranges::stable_sort(animation.events, {}, &AnimationEvent::time);

    return animation;
}

Vec4 animatedComponents(const PropertyValue& value)
{
    return std::visit(
        [](const auto& v) -> Vec4 {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, float>) {
                return Vec4(v, 0.0f, 0.0f, 0.0f);
            } else if constexpr (std::is_same_v<T, Vec2>) {
                return Vec4(v, 0.0f, 0.0f);
            } else if constexpr (std::is_same_v<T, Vec3>) {
                return Vec4(v, 0.0f);
            } else if constexpr (std::is_same_v<T, Vec4>) {
                return v;
            } else {
                return Vec4(0.0f);
            }
        },
        value
    );
}

PropertyValue animatedValue(PropertyType type, const Vec4& components)
{
    switch (type) {
    case PropertyType::Float: return components.x;
    case PropertyType::Vector2: return Vec2(components);
    case PropertyType::Vector3: return Vec3(components);
    default: return components;
    }
}

} // namespace yqlora
