#include "yqlora/animation/Animation.hpp"

#include <algorithm>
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
    switch (type) {
    case PropertyType::Float:
    case PropertyType::Vector2:
    case PropertyType::Vector3:
    case PropertyType::Vector4: return true;
    default: return false;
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

} // namespace yqlora
