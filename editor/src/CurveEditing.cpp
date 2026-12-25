#include "yqlora/editor/CurveEditing.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <iterator>
#include <utility>

namespace yqlora::editor {

namespace {

// Сколько точек кривой смотреть, подбирая окно: выбросы между ключами
// (касательные Free) тоже попадают.
constexpr int kFitSamples = 64;
// Запас окна сверху и снизу, доля размаха значений.
constexpr float kFitMargin = 0.1f;
constexpr float kHalf = 0.5f;

// Вставляет key в keys по времени (после ключей с тем же временем); его номер.
template <typename Key>
std::size_t insertByTime(std::vector<Key>& keys, Key key)
{
    const auto at = std::ranges::upper_bound(keys, key.time, std::less{}, &Key::time);
    const auto index = static_cast<std::size_t>(std::distance(keys.begin(), at));
    keys.insert(at, std::move(key));

    return index;
}

template <typename Key>
std::size_t moveByTime(std::vector<Key>& keys, std::size_t index, float time)
{
    if (index >= keys.size()) {
        return index;
    }
    Key key = keys[index];
    key.time = time;
    keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(index));

    return insertByTime(keys, std::move(key));
}

template <typename Key>
void removeAt(std::vector<Key>& keys, std::size_t index)
{
    if (index < keys.size()) {
        keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

template <Record T>
bool isRecordOf(const Property& property)
{
    const auto& fields = property.fields();

    return property.type() == PropertyType::Record && !fields.empty()
           && fields.front().ownerName() == RecordFields<T>::name();
}

} // namespace

Vec2 CurveView::toShare(const Vec2& point) const
{
    return {
        (point.x - timeMin) / (timeMax - timeMin),
        1.0f - (point.y - valueMin) / (valueMax - valueMin),
    };
}

Vec2 CurveView::fromShare(const Vec2& share) const
{
    return {
        glm::mix(timeMin, timeMax, share.x),
        glm::mix(valueMin, valueMax, 1.0f - share.y),
    };
}

CurveView fitCurveView(const Curve& curve, float from, float to)
{
    // Ноль всегда в окне: множители размера и скорости видно от него.
    float low = 0.0f;
    float high = 0.0f;
    for (int i = 0; i <= kFitSamples; ++i) {
        const float value = evaluate(
            curve,
            from + (to - from) * static_cast<float>(i) / static_cast<float>(kFitSamples)
        );
        low = std::min(low, value);
        high = std::max(high, value);
    }
    for (const CurveKey& key : curve.keys) {
        low = std::min(low, key.value);
        high = std::max(high, key.value);
    }
    const float margin = (high - low) * kFitMargin;
    low -= margin;
    high += margin;
    if (high - low < kMinCurveSpan) {
        const float center = (high + low) * kHalf;
        const bool fromZero = low >= 0.0f && center - kMinCurveSpan * kHalf < 0.0f;
        low = fromZero ? 0.0f : center - kMinCurveSpan * kHalf;
        high = low + kMinCurveSpan;
    }

    return {.timeMin = from, .timeMax = to, .valueMin = low, .valueMax = high};
}

std::size_t addCurveKey(Curve& curve, float time, float value)
{
    return insertByTime(curve.keys, CurveKey{.time = time, .value = value});
}

std::size_t moveCurveKey(Curve& curve, std::size_t index, float time, float value)
{
    if (index >= curve.keys.size()) {
        return index;
    }
    curve.keys[index].value = value;

    return moveByTime(curve.keys, index, time);
}

void removeCurveKey(Curve& curve, std::size_t index)
{
    removeAt(curve.keys, index);
}

void setCurveKeyTangent(Curve& curve, std::size_t index, CurveTangent tangent)
{
    if (index >= curve.keys.size()) {
        return;
    }
    if (tangent == CurveTangent::Free) {
        curve.keys[index].inSlope = inSlopeOf(curve, index);
        curve.keys[index].outSlope = outSlopeOf(curve, index);
    }
    curve.keys[index].tangent = tangent;
}

std::optional<std::size_t> curveKeyAt(const Curve& curve, const CurveView& view, const Vec2& share, float radius)
{
    std::optional<std::size_t> nearest;
    float best = radius;
    for (std::size_t i = 0; i < curve.keys.size(); ++i) {
        const float distance = glm::distance(view.toShare({curve.keys[i].time, curve.keys[i].value}), share);
        if (distance <= best) {
            best = distance;
            nearest = i;
        }
    }

    return nearest;
}

std::size_t addGradientColorKey(Gradient& gradient, float time)
{
    return insertByTime(gradient.colors, GradientColorKey{.time = time, .color = Vec3(evaluate(gradient, time))});
}

std::size_t addGradientAlphaKey(Gradient& gradient, float time)
{
    return insertByTime(gradient.alphas, GradientAlphaKey{.time = time, .alpha = evaluate(gradient, time).a});
}

std::size_t moveGradientColorKey(Gradient& gradient, std::size_t index, float time)
{
    return moveByTime(gradient.colors, index, time);
}

std::size_t moveGradientAlphaKey(Gradient& gradient, std::size_t index, float time)
{
    return moveByTime(gradient.alphas, index, time);
}

void removeGradientColorKey(Gradient& gradient, std::size_t index)
{
    removeAt(gradient.colors, index);
}

void removeGradientAlphaKey(Gradient& gradient, std::size_t index)
{
    removeAt(gradient.alphas, index);
}

bool isCurveProperty(const Property& property)
{
    return isRecordOf<Curve>(property);
}

bool isGradientProperty(const Property& property)
{
    return isRecordOf<Gradient>(property);
}

} // namespace yqlora::editor
