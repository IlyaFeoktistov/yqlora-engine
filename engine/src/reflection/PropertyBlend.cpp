#include "yqlora/reflection/PropertyBlend.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Доля, с которой значение без промежуточных сменяется на новое.
constexpr float kSwitchWeight = 0.5f;

template <typename T>
T lerp(const T& from, const T& to, float weight)
{
    return from + (to - from) * weight;
}

} // namespace

PropertyValue blendProperty(const PropertyValue& from, const PropertyValue& to, float weight)
{
    const float t = std::clamp(weight, 0.0f, 1.0f);
    // На краях - само значение: from + (to - from) * 1 в float не всегда to.
    if (t <= 0.0f) {
        return from;
    }
    if (t >= 1.0f) {
        return to;
    }
    if (from.index() != to.index()) {
        return t < kSwitchWeight ? from : to;
    }

    return std::visit(
        [&](const auto& source) -> PropertyValue {
            using T = std::remove_cvref_t<decltype(source)>;
            const T& target = std::get<T>(to);
            if constexpr (
                std::is_same_v<T, float> || std::is_same_v<T, Vec2> || std::is_same_v<T, Vec3>
                || std::is_same_v<T, Vec4>
            ) {
                return lerp(source, target, t);
            } else if constexpr (std::is_same_v<T, int>) {
                return static_cast<int>(std::lround(lerp(static_cast<float>(source), static_cast<float>(target), t)));
            } else if constexpr (std::is_same_v<T, RecordValue>) {
                if (source.fields.size() != target.fields.size()) {
                    return t < kSwitchWeight ? source : target;
                }
                RecordValue result;
                result.fields.reserve(source.fields.size());
                for (std::size_t i = 0; i < source.fields.size(); ++i) {
                    result.fields.push_back(blendProperty(source.fields[i], target.fields[i], t));
                }

                return result;
            } else {
                return t < kSwitchWeight ? source : target;
            }
        },
        from
    );
}

} // namespace yqlora
