#include "yqlora/editor/AnimationTimeline.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace yqlora::editor {

namespace {

constexpr float kDecade = 10.0f;
// Множители шага делений в каждой степени 10.
constexpr std::array<float, 3> kTickMultipliers{1.0f, 2.0f, 5.0f};
// Самый мелкий шаг делений, секунды: сотая доля.
constexpr float kSmallestTick = 0.01f;

} // namespace

void TimelineView::zoomAt(float x, float factor)
{
    const float time = xToTime(x);
    pixelsPerSecond = std::clamp(pixelsPerSecond * factor, kMinPixelsPerSecond, kMaxPixelsPerSecond);
    scroll = std::max(0.0f, time - x / pixelsPerSecond);
}

void TimelineView::scrollBy(float pixels)
{
    scroll = std::max(0.0f, scroll + pixels / pixelsPerSecond);
}

float TimelineView::tickStep(float minSpacing) const
{
    for (float decade = kSmallestTick;; decade *= kDecade) {
        for (const float multiplier : kTickMultipliers) {
            const float step = decade * multiplier;
            if (step * pixelsPerSecond >= minSpacing) {
                return step;
            }
        }
    }
}

std::vector<KeyRef> keysInBox(
    const AnimationData& animation,
    std::span<const std::size_t> rows,
    std::size_t first,
    std::size_t last,
    float from,
    float to
)
{
    std::vector<KeyRef> result;
    const float low = std::min(from, to);
    const float high = std::max(from, to);
    for (std::size_t row = std::min(first, last); row <= std::max(first, last) && row < rows.size(); ++row) {
        const std::size_t track = rows[row];
        if (track >= animation.tracks.size()) {
            continue;
        }
        const auto& keys = animation.tracks[track].keys;
        for (std::size_t key = 0; key < keys.size(); ++key) {
            if (keys[key].time >= low && keys[key].time <= high) {
                result.push_back({track, key});
            }
        }
    }

    return result;
}

} // namespace yqlora::editor
