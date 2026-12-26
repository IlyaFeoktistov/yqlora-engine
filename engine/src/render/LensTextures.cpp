#include "yqlora/render/BuiltinTextures.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace yqlora {

namespace {

constexpr int kLensTextureSize = 512;
constexpr int kChannels = 4;
constexpr std::uint8_t kOpaque = 255;
constexpr float kMaxByte = 255.0f;
constexpr float kPi = 3.14159265f;
// Одно и то же зерно - одна и та же картинка в каждой сборке.
constexpr std::uint32_t kDirtSeed = 20261227;
constexpr std::uint32_t kStarburstSeed = 1227;

// Пятна грязи: сколько, их радиусы в пикселях и сила.
constexpr int kDirtSpots = 160;
constexpr float kMinSpotRadius = 3.0f;
constexpr float kMaxSpotRadius = 48.0f;
constexpr float kMinSpotStrength = 0.03f;
constexpr float kMaxSpotStrength = 0.35f;
// Разводы: вытянутые пятна.
constexpr int kDirtStreaks = 24;
constexpr float kStreakStretch = 6.0f;

// Лучи звезды: сколько, их резкость и спад к краю.
constexpr int kStarRays = 12;
constexpr float kRaySharpness = 40.0f;
constexpr float kStarFalloff = 3.0f;

TextureData blankTexture()
{
    TextureData texture;
    texture.width = kLensTextureSize;
    texture.height = kLensTextureSize;
    texture.pixels.assign(static_cast<std::size_t>(kLensTextureSize * kLensTextureSize * kChannels), 0);
    // Множитель света, а не цвет: читается как есть.
    texture.sampling.colorSpace = ColorSpace::Linear;
    texture.sampling.wrap = TextureWrap::Clamp;
    for (std::size_t i = kChannels - 1; i < texture.pixels.size(); i += kChannels) {
        texture.pixels[i] = kOpaque;
    }

    return texture;
}

void store(TextureData& texture, const std::vector<float>& values, const std::vector<float>& tints)
{
    for (std::size_t i = 0; i < values.size(); ++i) {
        for (int channel = 0; channel < 3; ++channel) {
            const float value = std::clamp(values[i] * tints[i * 3 + channel], 0.0f, 1.0f);
            texture.pixels[i * kChannels + channel] = static_cast<std::uint8_t>(std::lround(value * kMaxByte));
        }
    }
}

} // namespace

TextureData makeLensDirtTexture()
{
    TextureData texture = blankTexture();
    const std::size_t count = static_cast<std::size_t>(kLensTextureSize * kLensTextureSize);
    std::vector<float> values(count, 0.0f);
    std::vector<float> tints(count * 3, 1.0f);
    std::mt19937 random(kDirtSeed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    const auto spot = [&](float stretch) {
        const float cx = unit(random) * kLensTextureSize;
        const float cy = unit(random) * kLensTextureSize;
        const float radius = kMinSpotRadius + std::pow(unit(random), 2.0f) * (kMaxSpotRadius - kMinSpotRadius);
        const float strength = kMinSpotStrength + unit(random) * (kMaxSpotStrength - kMinSpotStrength);
        const float angle = unit(random) * kPi;
        const float along = std::cos(angle);
        const float across = std::sin(angle);
        // Пыль чуть тёплая или холодная, а не серая.
        const float warm = 0.9f + unit(random) * 0.2f;
        const int reach = static_cast<int>(radius * stretch) + 1;
        for (int y = std::max(0, int(cy) - reach); y < std::min(kLensTextureSize, int(cy) + reach); ++y) {
            for (int x = std::max(0, int(cx) - reach); x < std::min(kLensTextureSize, int(cx) + reach); ++x) {
                const float dx = float(x) - cx;
                const float dy = float(y) - cy;
                const float u = (dx * along + dy * across) / stretch;
                const float v = -dx * across + dy * along;
                const float distance = std::sqrt(u * u + v * v) / radius;
                if (distance >= 1.0f) {
                    continue;
                }
                const float soft = 1.0f - distance * distance;
                const std::size_t index = static_cast<std::size_t>(y * kLensTextureSize + x);
                values[index] += strength * soft * soft;
                tints[index * 3] = warm;
                tints[index * 3 + 2] = 2.0f - warm;
            }
        }
    };
    for (int i = 0; i < kDirtSpots; ++i) {
        spot(1.0f);
    }
    for (int i = 0; i < kDirtStreaks; ++i) {
        spot(kStreakStretch);
    }
    store(texture, values, tints);

    return texture;
}

TextureData makeLensStarburstTexture()
{
    TextureData texture = blankTexture();
    const std::size_t count = static_cast<std::size_t>(kLensTextureSize * kLensTextureSize);
    std::vector<float> values(count, 0.0f);
    const std::vector<float> tints(count * 3, 1.0f);
    std::mt19937 random(kStarburstSeed);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    // У каждого луча своя сила: звезда не выглядит нарисованной циркулем.
    std::vector<float> rayStrength(kStarRays);
    for (float& strength : rayStrength) {
        strength = 0.5f + 0.5f * unit(random);
    }
    const float half = 0.5f * kLensTextureSize;
    for (int y = 0; y < kLensTextureSize; ++y) {
        for (int x = 0; x < kLensTextureSize; ++x) {
            const float dx = (float(x) + 0.5f - half) / half;
            const float dy = (float(y) + 0.5f - half) / half;
            const float radius = std::sqrt(dx * dx + dy * dy);
            const float angle = std::atan2(dy, dx) + kPi;
            const float sector = 2.0f * kPi / kStarRays;
            const int ray = std::min(static_cast<int>(angle / sector), kStarRays - 1);
            const float offset = angle - (float(ray) + 0.5f) * sector;
            const float rays = std::exp(-kRaySharpness * offset * offset / (sector * sector)) * rayStrength[ray];
            values[static_cast<std::size_t>(y * kLensTextureSize + x)] = rays * std::exp(-kStarFalloff * radius)
                                                                         * std::max(0.0f, 1.0f - radius);
        }
    }
    store(texture, values, tints);

    return texture;
}

} // namespace yqlora
