#include "RecordingDevice.hpp"
#include "TexturePixels.hpp"

#include <doctest/doctest.h>

#include <yqlora/import/TexturePrepare.hpp>
#include <yqlora/math/Half.hpp>
#include <yqlora/math/Math.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/GpuTexture.hpp>
#include <yqlora/rhi/Texture.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;

namespace {

constexpr int kSize = 64;
constexpr int kChannels = 4;
constexpr float kChannelMax = 255.0f;

// Плавный цветной узор: на нём видно ошибку сжатия, а не только на заливке.
TextureData pattern(int width, int height)
{
    TextureData texture;
    texture.width = width;
    texture.height = height;
    texture.pixels.resize(static_cast<std::size_t>(width * height * kChannels));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            std::uint8_t* pixel = &texture.pixels[static_cast<std::size_t>((y * width + x) * kChannels)];
            pixel[0] = static_cast<std::uint8_t>(x * 255 / std::max(width - 1, 1));
            pixel[1] = static_cast<std::uint8_t>(y * 255 / std::max(height - 1, 1));
            pixel[2] = static_cast<std::uint8_t>(128 + 100 * std::sin(0.2 * (x + y)));
            pixel[3] = 255;
        }
    }

    return texture;
}

// Карта нормалей полусферы: направления во все стороны.
TextureData normalDome()
{
    TextureData texture;
    texture.width = kSize;
    texture.height = kSize;
    texture.sampling.colorSpace = ColorSpace::Linear;
    texture.pixels.resize(static_cast<std::size_t>(kSize * kSize * kChannels));
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            constexpr auto kSide = static_cast<float>(kSize);
            Vec2 xy(
                (static_cast<float>(x) + 0.5f) / kSide * 2.0f - 1.0f,
                (static_cast<float>(y) + 0.5f) / kSide * 2.0f - 1.0f
            );
            xy *= 0.7f;
            const Vec3 normal = glm::normalize(Vec3(xy, std::sqrt(std::max(1.0f - glm::dot(xy, xy), 0.0f))));
            std::uint8_t* pixel = &texture.pixels[static_cast<std::size_t>((y * kSize + x) * kChannels)];
            for (int c = 0; c < 3; ++c) {
                pixel[c] = static_cast<std::uint8_t>((normal[c] * 0.5f + 0.5f) * kChannelMax + 0.5f);
            }
            pixel[3] = 255;
        }
    }

    return texture;
}

// Нормаль из пикселя RGBA8 так, как её читает normalFromMap: X и Y, Z
// восстанавливается.
Vec3 decodeNormal(const std::uint8_t* pixel)
{
    const Vec2 xy(pixel[0] / kChannelMax * 2.0f - 1.0f, pixel[1] / kChannelMax * 2.0f - 1.0f);

    return glm::normalize(Vec3(xy, std::sqrt(std::max(1.0f - glm::dot(xy, xy), 0.0f))));
}

} // namespace

TEST_CASE("Texture prepare: a compressed colour texture keeps its colour within the error of BC7")
{
    const TextureData source = pattern(kSize, kSize);
    TextureData texture = source;
    prepareTexture(texture, TextureUsage::Color, true);
    CHECK(texture.format == PixelFormat::Bc7);
    // Четыре канала по байту - один байт на пиксель: в четыре раза меньше.
    CHECK(textureLevel(texture, 0).size() == source.pixels.size() / 4);

    const std::vector<std::uint8_t> unpacked = firstPixels(texture);
    REQUIRE(unpacked.size() == source.pixels.size());
    double total = 0.0;
    int worst = 0;
    for (std::size_t i = 0; i < unpacked.size(); ++i) {
        const int error = std::abs(int(unpacked[i]) - int(source.pixels[i]));
        total += error;
        worst = std::max(worst, error);
    }
    CHECK(total / static_cast<double>(unpacked.size()) < 2.0);
    CHECK(worst <= 16);
}

TEST_CASE("Texture prepare: the mip chain is complete, the last level is 1x1, colour is filtered in linear light")
{
    TextureData texture = pattern(kSize, kSize / 2);
    prepareTexture(texture, TextureUsage::Color, true);
    // 64 x 32 -> 32 x 16 -> ... -> 1 x 1.
    CHECK(texture.mipLevels == 7);
    std::size_t total = 0;
    for (int level = 0; level < texture.mipLevels; ++level) {
        const auto bytes = textureLevel(texture, level);
        CHECK(
            bytes.size()
            == textureLevelBytes(PixelFormat::Bc7, rhi::mipSize(kSize, level), rhi::mipSize(kSize / 2, level))
        );
        total += bytes.size();
    }
    CHECK(total == texture.pixels.size());
    // Последний уровень - один блок.
    CHECK(textureLevel(texture, texture.mipLevels - 1).size() == 16);
    CHECK(textureLevel(texture, texture.mipLevels).empty());

    // Чёрный и белый рядом в sRGB: среднее в линейном свете - 188, а не 128.
    TextureData pair;
    pair.width = 2;
    pair.height = 1;
    pair.pixels = {0, 0, 0, 255, 255, 255, 255, 255};
    prepareTexture(pair, TextureUsage::Color, false);
    REQUIRE(pair.mipLevels == 2);
    CHECK(pair.format == PixelFormat::Rgba8);
    const auto top = textureLevel(pair, 1);
    CHECK(std::abs(int(top[0]) - 188) <= 1);
    CHECK(top[3] == 255);
}

TEST_CASE("Texture prepare: a normal map in BC5 keeps its directions, a mask is one channel")
{
    const TextureData source = normalDome();
    TextureData texture = source;
    prepareTexture(texture, TextureUsage::NormalMap, true);
    CHECK(texture.format == PixelFormat::Bc5);
    CHECK(texture.sampling.colorSpace == ColorSpace::Linear);
    const std::vector<std::uint8_t> unpacked = firstPixels(texture);
    REQUIRE(unpacked.size() == source.pixels.size());
    float worst = 0.0f;
    for (std::size_t i = 0; i < unpacked.size(); i += kChannels) {
        const float cosine = glm::dot(decodeNormal(&unpacked[i]), decodeNormal(&source.pixels[i]));
        worst = std::max(worst, std::acos(std::min(cosine, 1.0f)));
    }
    // Не больше двух градусов.
    CHECK(worst < glm::radians(2.0f));
    // Синий канал BC5 - ноль: Z восстанавливает шейдер.
    CHECK(unpacked[2] == 0);

    TextureData mask = pattern(kSize, kSize);
    prepareTexture(mask, TextureUsage::Mask, true);
    CHECK(mask.format == PixelFormat::Bc4);
    CHECK(mask.sampling.colorSpace == ColorSpace::Linear);
    // Половина байта на пиксель.
    CHECK(textureLevel(mask, 0).size() == static_cast<std::size_t>(kSize * kSize / 2));
}

TEST_CASE("Texture prepare: uncompressed and HDR textures get mips and keep their format")
{
    TextureData plain = pattern(kSize, kSize);
    prepareTexture(plain, TextureUsage::Color, false);
    CHECK(plain.format == PixelFormat::Rgba8);
    CHECK(plain.mipLevels == 7);
    CHECK(std::ranges::equal(textureLevel(plain, 0), pattern(kSize, kSize).pixels));

    TextureData hdr;
    hdr.width = 2;
    hdr.height = 2;
    hdr.format = PixelFormat::Rgba16Float;
    hdr.sampling.colorSpace = ColorSpace::Linear;
    for (const float value : {4.0f, 0.0f, 0.0f, 0.0f}) {
        for (int c = 0; c < kChannels; ++c) {
            const std::uint16_t half = math::toHalf(c == 3 ? 1.0f : value);
            hdr.pixels.insert(
                hdr.pixels.end(),
                reinterpret_cast<const std::uint8_t*>(&half),
                reinterpret_cast<const std::uint8_t*>(&half) + 2
            );
        }
    }
    prepareTexture(hdr, TextureUsage::Color, true);
    CHECK(hdr.format == PixelFormat::Rgba16Float);
    REQUIRE(hdr.mipLevels == 2);
    std::uint16_t red = 0;
    std::memcpy(&red, textureLevel(hdr, 1).data(), sizeof(red));
    // Среднее ярче 1 остаётся ярче 1.
    CHECK(math::fromHalf(red) == doctest::Approx(1.0f));

    // Без мипов и без сжатия - как было.
    TextureData single = pattern(4, 4);
    single.sampling.mipmaps = false;
    prepareTexture(single, TextureUsage::Color, false);
    CHECK(single.mipLevels == 1);
    CHECK(single.pixels == pattern(4, 4).pixels);
}

TEST_CASE("Texture prepare: a device without BC7 gets RGBA8 with the same mips")
{
    TextureData texture = pattern(kSize, kSize);
    prepareTexture(texture, TextureUsage::Color, true);
    const FrameTexture frame{.id = 1, .revision = 1, .data = &texture};

    RecordingDevice without;
    GpuTextureCache withoutCache(without);
    const rhi::TextureDesc& unpacked = withoutCache.texture(frame).desc();
    CHECK(unpacked.format == rhi::Format::Rgba8Srgb);
    CHECK(unpacked.mipsInPixels);

    RecordingDevice with;
    with.setLimits({.bc7 = true, .bc4bc5 = true});
    GpuTextureCache withCache(with);
    const rhi::TextureDesc& packed = withCache.texture(frame).desc();
    CHECK(packed.format == rhi::Format::Bc7Srgb);
    CHECK(packed.mipsInPixels);

    // Распакованная - все мипы в RGBA8.
    const TextureData rgba = decompressed(texture);
    CHECK(rgba.format == PixelFormat::Rgba8);
    CHECK(rgba.mipLevels == texture.mipLevels);
    CHECK(textureLevel(rgba, texture.mipLevels - 1).size() == static_cast<std::size_t>(kChannels));
}
