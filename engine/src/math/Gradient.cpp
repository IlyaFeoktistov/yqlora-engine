#include "yqlora/math/Gradient.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Значение ключей keys (поле value) в момент time: между соседями -
// смешение или ступенька, за краями - крайнее.
template <typename Key, typename Value>
Value sample(const std::vector<Key>& keys, Value Key::* value, float time, GradientMode mode, const Value& none)
{
    if (keys.empty()) {
        return none;
    }
    if (time <= keys.front().time) {
        return keys.front().*value;
    }
    if (time >= keys.back().time) {
        return keys.back().*value;
    }
    const auto after = std::ranges::upper_bound(keys, time, {}, &Key::time);
    const Key& b = *after;
    const Key& a = *(after - 1);
    if (mode == GradientMode::Fixed) {
        return a.*value;
    }
    const float span = b.time - a.time;
    const float s = span > 0.0f ? (time - a.time) / span : 1.0f;

    return a.*value + (b.*value - a.*value) * s;
}

} // namespace

Vec4 evaluate(const Gradient& gradient, float time)
{
    const Vec3 color = sample(gradient.colors, &GradientColorKey::color, time, gradient.mode, Vec3(1.0f));
    const float alpha = sample(gradient.alphas, &GradientAlphaKey::alpha, time, gradient.mode, 1.0f);

    return {color, alpha};
}

void sortKeys(Gradient& gradient)
{
    std::ranges::stable_sort(gradient.colors, {}, &GradientColorKey::time);
    std::ranges::stable_sort(gradient.alphas, {}, &GradientAlphaKey::time);
}

} // namespace yqlora
