#include "yqlora/animation/TrackSampler.hpp"

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/EnumNames.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>
#include <variant>

namespace yqlora {

namespace {

// Цвет из sRGB в линейный и обратно; альфа как есть. У Vec3 w не используется.
Vec4 toLinear(const Vec4& color)
{
    return math::srgbToLinear(color);
}

Vec4 toSrgb(const Vec4& color)
{
    return {math::linearToSrgb(color.r), math::linearToSrgb(color.g), math::linearToSrgb(color.b), color.a};
}

// Значение ключа в виде свойства: имя перечисления - EnumValue, путь - NodeRef.
std::optional<PropertyValue> stepValue(
    const PropertyValue& key,
    const Property& property,
    const NodePathResolver& resolveNode,
    std::string& error
)
{
    switch (property.type()) {
    case PropertyType::Enum: {
        const std::string& name = std::get<std::string>(key);
        const auto& names = property.enumNames();
        const auto found = std::ranges::find(names, name);
        if (found == names.end()) {
            error = std::format("'{}' has no value '{}'", property.name(), name);

            return std::nullopt;
        }

        return EnumValue{static_cast<int>(std::distance(names.begin(), found))};
    }
    case PropertyType::Node: return resolveNode ? resolveNode(std::get<std::string>(key)) : NodeRef{};
    default: return key;
    }
}

} // namespace

std::optional<TrackSampler> TrackSampler::make(
    const AnimationTrack& track,
    const Property& property,
    const NodePathResolver& resolveNode,
    std::string& error
)
{
    if (!isAnimatable(property.type())) {
        error = std::format("'{}' cannot be animated", property.name());

        return std::nullopt;
    }
    if (track.type != property.type()) {
        error = std::format(
            "the track is {}, but '{}' is {}",
            enumName(track.type),
            property.name(),
            enumName(property.type())
        );

        return std::nullopt;
    }
    const PropertyType keyType = keyValueType(track.type);
    for (const AnimationKey& key : track.keys) {
        if (propertyTypeOf(key.value) != keyType) {
            error = std::format("a key at {} s is not {}", key.time, enumName(keyType));

            return std::nullopt;
        }
    }
    TrackSampler sampler;
    sampler.m_type = track.type;
    if (isInterpolated(track.type)) {
        sampler.m_color = property.hint() == PropertyHint::Color;
        sampler.m_quaternion = property.hint() == PropertyHint::Quaternion && track.type == PropertyType::Vector4;
        // q и -q - один поворот: ключ берётся тем знаком, что ближе к
        // прошлому, тогда числа между ключами идут по кратчайшей дуге.
        Vec4 previous(0.0f);
        sampler.m_components.resize(static_cast<std::size_t>(interpolatedComponents(track.type)));
        for (const AnimationKey& key : track.keys) {
            Vec4 value = animatedComponents(key.value);
            if (sampler.m_color) {
                value = toLinear(value);
            }
            if (sampler.m_quaternion) {
                value = glm::dot(value, previous) < 0.0f ? -value : value;
                previous = value;
            }
            for (std::size_t i = 0; i < sampler.m_components.size(); ++i) {
                const auto c = static_cast<glm::length_t>(i);
                sampler.m_components[i].keys.push_back({
                    .time = key.time,
                    .value = value[c],
                    .tangent = key.tangent,
                    .inSlope = key.inSlope[c],
                    .outSlope = key.outSlope[c],
                });
            }
        }

        return sampler;
    }
    for (const AnimationKey& key : track.keys) {
        auto value = stepValue(key.value, property, resolveNode, error);
        if (!value) {
            return std::nullopt;
        }
        sampler.m_times.push_back(key.time);
        sampler.m_steps.push_back(std::move(*value));
    }

    return sampler;
}

PropertyValue TrackSampler::sample(float time) const
{
    if (!m_components.empty()) {
        if (m_components.front().keys.empty()) {
            return defaultPropertyValue(m_type);
        }
        Vec4 value(0.0f);
        for (std::size_t i = 0; i < m_components.size(); ++i) {
            value[static_cast<glm::length_t>(i)] = evaluate(m_components[i], time);
        }

        if (m_quaternion) {
            const float length = glm::length(value);
            value = length > 0.0f ? value / length : Vec4(0.0f, 0.0f, 0.0f, 1.0f);
        }

        return animatedValue(m_type, m_color ? toSrgb(value) : value);
    }
    if (m_steps.empty()) {
        return defaultPropertyValue(m_type);
    }
    // Последний ключ не позже time; до первого ключа - первый.
    const auto after = std::ranges::upper_bound(m_times, time);
    const auto index = after == m_times.begin() ? 0 : std::distance(m_times.begin(), after) - 1;

    return m_steps[static_cast<std::size_t>(index)];
}

} // namespace yqlora
