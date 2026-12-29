#include "yqlora/editor/TerrainImages.hpp"

#include "yqlora/math/Math.hpp"
#include "yqlora/terrain/TerrainData.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora::editor {

namespace {

constexpr float kFullByte = 255.0f;

// Значение картинки по прямой между точками в доле (u, v) её сторон; v = 0 -
// низ картинки (-Z ландшафта).
template <typename Image>
float sampleImage(const Image& image, float u, float v)
{
    const float gx = std::clamp(u * static_cast<float>(image.width - 1), 0.0f, static_cast<float>(image.width - 1));
    const float gy = std::clamp(
        (1.0f - v) * static_cast<float>(image.height - 1),
        0.0f,
        static_cast<float>(image.height - 1)
    );
    const int x0 = static_cast<int>(gx);
    const int y0 = static_cast<int>(gy);
    const int x1 = std::min(x0 + 1, image.width - 1);
    const int y1 = std::min(y0 + 1, image.height - 1);
    const auto at = [&](int x, int y) {
        return static_cast<float>(image.values[static_cast<std::size_t>(y * image.width + x)]);
    };
    const float fx = gx - static_cast<float>(x0);
    const float fy = gy - static_cast<float>(y0);

    return glm::mix(glm::mix(at(x0, y0), at(x1, y0), fx), glm::mix(at(x0, y1), at(x1, y1), fx), fy);
}

// Доля стороны точки i из count (концы - края).
float share(int i, int count)
{
    return count > 1 ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.0f;
}

} // namespace

HeightImage terrainHeightImage(const TerrainData& data)
{
    const int side = terrainSamples(data.settings);
    HeightImage image{.width = side, .height = side, .values = {}};
    image.values.resize(data.heights.size());
    for (int z = 0; z < side; ++z) {
        const int row = side - 1 - z;
        for (int x = 0; x < side; ++x) {
            image.values[static_cast<std::size_t>(row * side + x)] = data.heights[static_cast<std::size_t>(
                z * side + x
            )];
        }
    }

    return image;
}

bool applyTerrainHeightImage(TerrainData& data, const HeightImage& image)
{
    if (image.width <= 0 || image.height <= 0
        || image.values.size() != static_cast<std::size_t>(image.width * image.height)) {
        return false;
    }
    const int side = terrainSamples(data.settings);
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            data.heights[static_cast<std::size_t>(z * side + x)] = static_cast<std::uint16_t>(
                std::lround(sampleImage(image, share(x, side), share(z, side)))
            );
        }
    }

    return true;
}

WeightImage terrainWeightImage(const TerrainData& data, int layer)
{
    if (layer < 0 || static_cast<std::size_t>(layer) >= data.weights.size()) {
        return {};
    }
    const int side = data.settings.weightResolution;
    const std::vector<std::uint8_t>& weights = data.weights[static_cast<std::size_t>(layer)];
    WeightImage image{.width = side, .height = side, .values = {}};
    image.values.resize(weights.size());
    for (int z = 0; z < side; ++z) {
        const int row = side - 1 - z;
        std::copy_n(
            weights.begin() + static_cast<std::ptrdiff_t>(z * side),
            side,
            image.values.begin() + static_cast<std::ptrdiff_t>(row * side)
        );
    }

    return image;
}

bool applyTerrainWeightImage(TerrainData& data, int layer, const WeightImage& image)
{
    if (layer < 0 || static_cast<std::size_t>(layer) >= data.weights.size() || image.width <= 0 || image.height <= 0
        || image.values.size() != static_cast<std::size_t>(image.width * image.height)) {
        return false;
    }
    const auto chosen = static_cast<std::size_t>(layer);
    const int side = data.settings.weightResolution;
    // Слой, которому достаётся остаток, если у других веса не было.
    const std::size_t neighbour = chosen == 0 ? 1 : chosen - 1;
    for (int z = 0; z < side; ++z) {
        for (int x = 0; x < side; ++x) {
            const auto texel = static_cast<std::size_t>(z * side + x);
            const auto weight = static_cast<int>(
                std::lround(std::clamp(sampleImage(image, share(x, side), share(z, side)), 0.0f, kFullByte))
            );
            const int rest = kFullTerrainWeight - weight;
            data.weights[chosen][texel] = static_cast<std::uint8_t>(weight);
            int others = 0;
            for (std::size_t other = 0; other < data.weights.size(); ++other) {
                others += other == chosen ? 0 : data.weights[other][texel];
            }
            if (data.weights.size() == 1) {
                data.weights[chosen][texel] = kFullTerrainWeight;
                continue;
            }
            if (others == 0) {
                data.weights[neighbour][texel] = static_cast<std::uint8_t>(rest);
                continue;
            }
            // В прежней пропорции; остаток округления - самому тяжёлому.
            std::size_t heaviest = neighbour;
            for (std::size_t other = 0; other < data.weights.size(); ++other) {
                if (other != chosen && data.weights[other][texel] > data.weights[heaviest][texel]) {
                    heaviest = other;
                }
            }
            int given = 0;
            for (std::size_t other = 0; other < data.weights.size(); ++other) {
                if (other != chosen) {
                    data.weights[other][texel] = static_cast<std::uint8_t>(data.weights[other][texel] * rest / others);
                    given += data.weights[other][texel];
                }
            }
            data.weights[heaviest][texel] = static_cast<std::uint8_t>(data.weights[heaviest][texel] + rest - given);
        }
    }

    return true;
}

} // namespace yqlora::editor
