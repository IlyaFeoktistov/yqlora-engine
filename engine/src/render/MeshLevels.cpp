#include "yqlora/render/MeshLevels.hpp"

#include "yqlora/render/FrameData.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

float screenShare(const Bounds& bounds, const CameraData& camera)
{
    const float radius = glm::length(bounds.max - bounds.min) * 0.5f;
    // projection[1][1] - котангенс половины угла обзора по вертикали у
    // перспективы и 2 / высота у ортографической; projection[3][3] - 0 у
    // перспективы, 1 у ортографической.
    const float scale = camera.projection[1][1];
    if (camera.projection[3][3] != 0.0f) {
        return radius * scale;
    }
    const float distance = glm::length((bounds.min + bounds.max) * 0.5f - camera.position);
    if (distance <= radius) {
        return std::max(1.0f, radius * scale);
    }

    return radius * scale / distance;
}

LevelChoice chooseLevels(const MeshData& mesh, float share, int bias, float impostorScreenSize)
{
    const std::size_t thresholds = mesh.lods.size() + (impostorScreenSize > 0.0f ? 1 : 0);
    const auto last = static_cast<int>(thresholds);
    const auto shifted = [&](std::size_t level) {
        return static_cast<std::size_t>(std::clamp(static_cast<int>(level) + bias, 0, last));
    };
    // Порог уровня i (i >= 1) - lods[i - 1].screenSize, за ними - порог
    // импостера; пороги убывают.
    for (std::size_t i = 1; i <= thresholds; ++i) {
        // Импостер раньше последнего уровня меша не встаёт: пороги не растут.
        const float threshold = i <= mesh.lods.size()
                                    ? mesh.lods[i - 1].screenSize
                                    : std::min(
                                          impostorScreenSize,
                                          mesh.lods.empty() ? impostorScreenSize : mesh.lods.back().screenSize
                                      );
        const float low = threshold * (1.0f - kLodFadeBand);
        const float high = threshold * (1.0f + kLodFadeBand);
        if (share >= high) {
            return {.level = shifted(i - 1), .next = shifted(i - 1)};
        }
        if (share > low) {
            const LevelChoice choice{
                .level = shifted(i - 1),
                .next = shifted(i),
                .blend = (high - share) / (high - low)
            };

            return choice.level == choice.next ? LevelChoice{.level = choice.level, .next = choice.level} : choice;
        }
    }

    return {.level = shifted(thresholds), .next = shifted(thresholds)};
}

} // namespace yqlora
