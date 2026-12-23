#include "yqlora/render/TextureData.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/rhi/Texture.hpp"

#include <bc7decomp.h>
#include <rgbcx.h>

#include <algorithm>
#include <array>
#include <cstring>

namespace yqlora {

namespace {

constexpr int kChannels = 4;
constexpr int kRed = 0;
constexpr int kGreen = 1;
constexpr int kBlue = 2;
constexpr int kAlpha = 3;
constexpr std::uint8_t kFull = 255;
constexpr float kChannelMax = 255.0f;
constexpr int kBlockPixels = rhi::kBlockSize * rhi::kBlockSize;

// Формат устройства того же размера: от него размеры мипов в байтах.
rhi::Format sizeFormat(PixelFormat format)
{
    switch (format) {
    case PixelFormat::Rgba8: return rhi::Format::Rgba8;
    case PixelFormat::Rgba16Float: return rhi::Format::Rgba16Float;
    case PixelFormat::Bc7: return rhi::Format::Bc7;
    case PixelFormat::Bc5: return rhi::Format::Bc5;
    case PixelFormat::Bc4: return rhi::Format::Bc4;
    }

    return rhi::Format::None;
}

int levelCount(const TextureData& texture)
{
    return std::max(texture.mipLevels, 1);
}

// Блок 4 x 4 сжатого формата в RGBA8, каналы как при чтении в шейдере.
std::array<std::uint8_t, kBlockPixels * kChannels> unpackBlock(PixelFormat format, const std::uint8_t* block)
{
    std::array<std::uint8_t, kBlockPixels * kChannels> pixels{};
    for (int i = 0; i < kBlockPixels; ++i) {
        pixels[static_cast<std::size_t>(i * kChannels + kAlpha)] = kFull;
    }
    switch (format) {
    case PixelFormat::Bc7: bc7decomp::unpack_bc7(block, reinterpret_cast<bc7decomp::color_rgba*>(pixels.data())); break;
    case PixelFormat::Bc5: rgbcx::unpack_bc5(block, pixels.data(), kRed, kGreen, kChannels); break;
    case PixelFormat::Bc4: rgbcx::unpack_bc4(block, pixels.data() + kRed, kChannels); break;
    case PixelFormat::Rgba8:
    case PixelFormat::Rgba16Float: break;
    }

    return pixels;
}

} // namespace

bool isCompressed(PixelFormat format)
{
    return rhi::isBlockFormat(sizeFormat(format));
}

std::size_t textureLevelBytes(PixelFormat format, int width, int height)
{
    return rhi::levelByteSize(sizeFormat(format), width, height);
}

std::span<const std::uint8_t> textureLevel(const TextureData& texture, int level)
{
    if (level < 0 || level >= levelCount(texture)) {
        return {};
    }
    std::size_t offset = 0;
    for (int i = 0; i < level; ++i) {
        offset += textureLevelBytes(texture.format, rhi::mipSize(texture.width, i), rhi::mipSize(texture.height, i));
    }
    const std::size_t size = textureLevelBytes(
        texture.format,
        rhi::mipSize(texture.width, level),
        rhi::mipSize(texture.height, level)
    );
    if (offset + size > texture.pixels.size()) {
        return {};
    }

    return std::span(texture.pixels).subspan(offset, size);
}

TextureData decompressed(const TextureData& texture)
{
    if (!isCompressed(texture.format)) {
        return texture;
    }
    TextureData result = texture;
    result.format = PixelFormat::Rgba8;
    result.pixels.clear();
    const std::size_t blockBytes = textureLevelBytes(texture.format, 1, 1);
    for (int level = 0; level < levelCount(texture); ++level) {
        const int width = rhi::mipSize(texture.width, level);
        const int height = rhi::mipSize(texture.height, level);
        const std::span<const std::uint8_t> blocks = textureLevel(texture, level);
        const std::size_t start = result.pixels.size();
        result.pixels.resize(start + textureLevelBytes(PixelFormat::Rgba8, width, height));
        const int blocksWide = (width + rhi::kBlockSize - 1) / rhi::kBlockSize;
        for (std::size_t b = 0; b * blockBytes < blocks.size(); ++b) {
            const auto pixels = unpackBlock(texture.format, blocks.data() + b * blockBytes);
            const int blockX = static_cast<int>(b) % blocksWide * rhi::kBlockSize;
            const int blockY = static_cast<int>(b) / blocksWide * rhi::kBlockSize;
            // Блок у края мипа (меньше 4 пикселей) пишется только своей частью.
            for (int y = 0; y < rhi::kBlockSize && blockY + y < height; ++y) {
                for (int x = 0; x < rhi::kBlockSize && blockX + x < width; ++x) {
                    std::memcpy(
                        result.pixels.data() + start
                            + static_cast<std::size_t>(((blockY + y) * width + blockX + x) * kChannels),
                        pixels.data() + (y * rhi::kBlockSize + x) * kChannels,
                        kChannels
                    );
                }
            }
        }
    }

    return result;
}

std::vector<std::uint8_t> displayPixels(const TextureData& texture)
{
    const std::span<const std::uint8_t> first = textureLevel(texture, 0);
    if (texture.format == PixelFormat::Rgba8) {
        return {first.begin(), first.end()};
    }
    if (isCompressed(texture.format)) {
        TextureData top = texture;
        top.mipLevels = 1;
        top.pixels.assign(first.begin(), first.end());
        std::vector<std::uint8_t> pixels = decompressed(top).pixels;
        if (texture.format == PixelFormat::Bc4) {
            for (std::size_t i = 0; i < pixels.size(); i += kChannels) {
                pixels[i + kGreen] = pixels[i + kRed];
                pixels[i + kBlue] = pixels[i + kRed];
            }
        }

        return pixels;
    }

    const std::size_t count = first.size() / sizeof(std::uint16_t);
    std::vector<std::uint8_t> result(count);
    for (std::size_t i = 0; i < count; ++i) {
        std::uint16_t half = 0;
        std::memcpy(&half, first.data() + i * sizeof(half), sizeof(half));
        float value = std::clamp(math::fromHalf(half), 0.0f, 1.0f);
        if (i % kChannels != kAlpha) {
            value = math::linearToSrgb(value);
        }
        result[i] = static_cast<std::uint8_t>(value * kChannelMax + 0.5f);
    }

    return result;
}

} // namespace yqlora
