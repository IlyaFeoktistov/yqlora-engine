#include "yqlora/ui/BuiltinSprites.hpp"

#include "yqlora/math/Math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>

namespace yqlora {

namespace {

constexpr int kChannels = 4;
constexpr float kMaxByte = 255.0f;
using math::kHalf;

// Фоны: сторона картинки, радиус углов и граница разреза с запасом на
// сглаженный край.
constexpr int kBackgroundSize = 32;
constexpr float kRoundedRadius = 10.0f;
constexpr int kRoundedSlice = 12;
constexpr float kFieldRadius = 4.0f;
constexpr int kFieldSlice = 6;

// Значки: сторона и толщина линии.
constexpr int kIconSize = 64;
// Картинка частицы крупнее значков: частица бывает и на полэкрана.
constexpr int kParticleSpriteSize = 256;
constexpr float kCheckmarkWidth = 7.0f;
constexpr float kKnobMargin = 2.0f;
constexpr int kArrowSize = 32;
constexpr float kArrowWidth = 4.0f;

// Логотип движка: кольцо и буква Y в нём, размеры в долях стороны.
constexpr int kLogoSize = 256;
constexpr float kLogoRingRadius = 0.44f;
constexpr float kLogoRingWidth = 0.045f;
constexpr float kLogoStrokeWidth = 0.08f;
constexpr Vec2 kLogoFork{0.5f, 0.53f};
constexpr std::array<Vec2, 3> kLogoArms{{{0.3f, 0.27f}, kLogoFork, {0.7f, 0.27f}}};
constexpr std::array<Vec2, 2> kLogoStem{{kLogoFork, {0.5f, 0.78f}}};

// Ломаные значков в долях стороны: галочка и стрелка вниз.
constexpr std::array<Vec2, 3> kCheckmarkPoints{{{0.2f, 0.53f}, {0.42f, 0.74f}, {0.8f, 0.28f}}};
constexpr std::array<Vec2, 3> kArrowPoints{{{0.25f, 0.38f}, {0.5f, 0.63f}, {0.75f, 0.38f}}};

// Непрозрачность в точке картинки, от 0 до 1.
using Coverage = std::function<float(const Vec2& point)>;

// Покрытие пикселя формой по расстоянию до неё со знаком (меньше нуля -
// внутри): край сглажен на пиксель.
float edge(float distance)
{
    return std::clamp(kHalf - distance, 0.0f, 1.0f);
}

// Белая картинка size x size, альфа - coverage в середине пикселя.
TextureData rasterize(int size, const Coverage& coverage, bool mipmaps)
{
    TextureData texture;
    texture.width = size;
    texture.height = size;
    texture.sampling = {.wrap = TextureWrap::Clamp, .mipmaps = mipmaps};
    texture.pixels.resize(static_cast<std::size_t>(size * size * kChannels));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const Vec2 center(static_cast<float>(x) + kHalf, static_cast<float>(y) + kHalf);
            std::uint8_t* pixel = &texture.pixels[static_cast<std::size_t>((y * size + x) * kChannels)];
            pixel[0] = pixel[1] = pixel[2] = static_cast<std::uint8_t>(kMaxByte);
            pixel[3] = static_cast<std::uint8_t>(std::lround(coverage(center) * kMaxByte));
        }
    }

    return texture;
}

// Не форма с краем, а спад: 1 в середине, 0 у края, плавно (1 - r^2)^2.
TextureData softCircle(int size)
{
    const float radius = static_cast<float>(size) * kHalf;

    return rasterize(
        size,
        [&](const Vec2& point) {
            const float r = std::min(glm::length(point - Vec2(radius)) / radius, 1.0f);

            return (1.0f - r * r) * (1.0f - r * r);
        },
        true
    );
}

// Прямоугольник от 0 до size со скруглёнными углами радиуса radius.
float roundedRectDistance(const Vec2& point, float size, float radius)
{
    const Vec2 halfSize(size * kHalf);
    const Vec2 q = glm::abs(point - halfSize) - halfSize + Vec2(radius);

    return glm::length(glm::max(q, Vec2(0.0f))) + std::min(std::max(q.x, q.y), 0.0f) - radius;
}

// Отрезок от a до b толщиной width с круглыми концами.
float segmentDistance(const Vec2& point, const Vec2& a, const Vec2& b, float width)
{
    const Vec2 ab = b - a;
    const float t = std::clamp(glm::dot(point - a, ab) / glm::dot(ab, ab), 0.0f, 1.0f);

    return glm::length(point - (a + ab * t)) - width * kHalf;
}

// Ломаная через точки в долях стороны size.
float polylineDistance(const Vec2& point, std::span<const Vec2> fractions, float size, float width)
{
    float nearest = std::numeric_limits<float>::max();
    const Vec2* previous = nullptr;
    for (const Vec2& fraction : fractions) {
        if (previous) {
            nearest = std::min(nearest, segmentDistance(point, *previous * size, fraction * size, width));
        }
        previous = &fraction;
    }

    return nearest;
}

TextureData slicedBackground(float radius, int slice)
{
    const auto size = static_cast<float>(kBackgroundSize);
    TextureData texture = rasterize(
        kBackgroundSize,
        [&](const Vec2& point) {
            return edge(roundedRectDistance(point, size, radius));
        },
        false
    );
    texture.slice = {.left = slice, .top = slice, .right = slice, .bottom = slice};

    return texture;
}

} // namespace

TextureData makeRoundedSprite()
{
    return slicedBackground(kRoundedRadius, kRoundedSlice);
}

TextureData makeFieldSprite()
{
    return slicedBackground(kFieldRadius, kFieldSlice);
}

TextureData makeCheckmarkSprite()
{
    const auto size = static_cast<float>(kIconSize);

    return rasterize(
        kIconSize,
        [&](const Vec2& point) {
            return edge(polylineDistance(point, kCheckmarkPoints, size, kCheckmarkWidth));
        },
        true
    );
}

TextureData makeKnobSprite()
{
    const auto size = static_cast<float>(kIconSize);

    return rasterize(
        kIconSize,
        [&](const Vec2& point) {
            return edge(glm::length(point - Vec2(size * kHalf)) - (size * kHalf - kKnobMargin));
        },
        true
    );
}

TextureData makeArrowSprite()
{
    const auto size = static_cast<float>(kArrowSize);

    return rasterize(
        kArrowSize,
        [&](const Vec2& point) {
            return edge(polylineDistance(point, kArrowPoints, size, kArrowWidth));
        },
        true
    );
}

TextureData makeSoftCircleSprite()
{
    return softCircle(kIconSize);
}

TextureData makeParticleSprite()
{
    return softCircle(kParticleSpriteSize);
}

TextureData makeEngineLogoSprite()
{
    const auto size = static_cast<float>(kLogoSize);
    const float ringRadius = kLogoRingRadius * size;
    const float ringWidth = kLogoRingWidth * size;
    const float stroke = kLogoStrokeWidth * size;

    return rasterize(
        kLogoSize,
        [&](const Vec2& point) {
            const float ring = std::abs(glm::length(point - Vec2(size * kHalf)) - ringRadius) - ringWidth * kHalf;
            const float letter = std::min(
                polylineDistance(point, kLogoArms, size, stroke),
                polylineDistance(point, kLogoStem, size, stroke)
            );

            return edge(std::min(ring, letter));
        },
        true
    );
}

} // namespace yqlora
