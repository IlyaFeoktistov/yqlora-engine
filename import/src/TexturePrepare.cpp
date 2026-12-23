#include "yqlora/import/TexturePrepare.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/rhi/Texture.hpp"

#include <bc7enc.h>
#include <rgbcx.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace yqlora {

namespace {

constexpr int kChannels = 4;
constexpr int kRed = 0;
constexpr int kGreen = 1;
constexpr float kChannelMax = 255.0f;
constexpr int kBlockPixels = rhi::kBlockSize * rhi::kBlockSize;
// Нормаль в [0, 1] каждой осью: n * 0.5 + 0.5.
constexpr float kNormalHalf = 0.5f;

// Мип в линейных float, RGBA.
struct Level {
    int width = 0;
    int height = 0;
    std::vector<Vec4> pixels;

    const Vec4& at(int x, int y) const
    {
        return pixels[static_cast<std::size_t>(std::min(y, height - 1) * width + std::min(x, width - 1))];
    }
};

Level toLinear(const TextureData& texture)
{
    Level level{texture.width, texture.height, {}};
    const std::size_t count = static_cast<std::size_t>(texture.width) * static_cast<std::size_t>(texture.height);
    level.pixels.resize(count);
    const bool srgb = texture.sampling.colorSpace == ColorSpace::Srgb;
    for (std::size_t i = 0; i < count; ++i) {
        Vec4& pixel = level.pixels[i];
        for (int c = 0; c < kChannels; ++c) {
            float value = 0.0f;
            if (texture.format == PixelFormat::Rgba16Float) {
                std::uint16_t half = 0;
                std::memcpy(&half, texture.pixels.data() + (i * kChannels + c) * sizeof(half), sizeof(half));
                value = math::fromHalf(half);
            } else {
                value = texture.pixels[i * kChannels + static_cast<std::size_t>(c)] / kChannelMax;
                if (srgb && c < kChannels - 1) {
                    value = math::srgbToLinear(value);
                }
            }
            pixel[c] = value;
        }
    }

    return level;
}

// Следующий мип: каждые 2 x 2 пикселя в один (у нечётной стороны крайний
// ряд берётся дважды).
Level halve(const Level& source, TextureUsage usage, bool weightByAlpha)
{
    Level level{std::max(source.width / 2, 1), std::max(source.height / 2, 1), {}};
    level.pixels.resize(static_cast<std::size_t>(level.width) * static_cast<std::size_t>(level.height));
    for (int y = 0; y < level.height; ++y) {
        for (int x = 0; x < level.width; ++x) {
            const std::array<Vec4, 4> samples{
                source.at(2 * x, 2 * y),
                source.at(2 * x + 1, 2 * y),
                source.at(2 * x, 2 * y + 1),
                source.at(2 * x + 1, 2 * y + 1),
            };
            Vec4 result(0.0f);
            if (usage == TextureUsage::NormalMap) {
                Vec3 normal(0.0f);
                for (const Vec4& sample : samples) {
                    normal += Vec3(sample) / kNormalHalf - Vec3(1.0f);
                    result.a += sample.a;
                }
                const float length = glm::length(normal);
                normal = length > 0.0f ? normal / length : Vec3(0.0f, 0.0f, 1.0f);
                result = Vec4(normal * kNormalHalf + Vec3(kNormalHalf), result.a / samples.size());
            } else {
                float alpha = 0.0f;
                Vec3 color(0.0f);
                Vec3 plain(0.0f);
                for (const Vec4& sample : samples) {
                    color += Vec3(sample) * sample.a;
                    plain += Vec3(sample);
                    alpha += sample.a;
                }
                const auto count = static_cast<float>(samples.size());
                const Vec3 rgb = weightByAlpha && alpha > 0.0f ? color / alpha : plain / count;
                result = Vec4(rgb, alpha / count);
            }
            level.pixels[static_cast<std::size_t>(y * level.width + x)] = result;
        }
    }

    return level;
}

std::vector<std::uint8_t> toRgba8(const Level& level, bool srgb)
{
    std::vector<std::uint8_t> bytes(level.pixels.size() * kChannels);
    for (std::size_t i = 0; i < level.pixels.size(); ++i) {
        for (int c = 0; c < kChannels; ++c) {
            float value = std::clamp(level.pixels[i][c], 0.0f, 1.0f);
            if (srgb && c < kChannels - 1) {
                value = math::linearToSrgb(value);
            }
            bytes[i * kChannels + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(value * kChannelMax + 0.5f);
        }
    }

    return bytes;
}

std::vector<std::uint8_t> toHalf(const Level& level)
{
    std::vector<std::uint8_t> bytes(level.pixels.size() * kChannels * sizeof(std::uint16_t));
    for (std::size_t i = 0; i < level.pixels.size(); ++i) {
        for (int c = 0; c < kChannels; ++c) {
            const std::uint16_t half = math::toHalf(level.pixels[i][c]);
            std::memcpy(
                bytes.data() + (i * kChannels + static_cast<std::size_t>(c)) * sizeof(half),
                &half,
                sizeof(half)
            );
        }
    }

    return bytes;
}

PixelFormat compressedFormat(TextureUsage usage)
{
    switch (usage) {
    case TextureUsage::NormalMap: return PixelFormat::Bc5;
    case TextureUsage::Mask: return PixelFormat::Bc4;
    case TextureUsage::Color: break;
    }

    return PixelFormat::Bc7;
}

void initEncoders()
{
    static std::once_flag once;
    std::call_once(once, [] {
        bc7enc_compress_block_init();
        rgbcx::init();
    });
}

// Сжимает мип RGBA8 width x height в format, ряды блоков - во всех ядрах.
std::vector<std::uint8_t> compress(
    const std::vector<std::uint8_t>& rgba,
    int width,
    int height,
    PixelFormat format,
    bool perceptual
)
{
    initEncoders();
    const int blocksWide = (width + rhi::kBlockSize - 1) / rhi::kBlockSize;
    const int blocksHigh = (height + rhi::kBlockSize - 1) / rhi::kBlockSize;
    const std::size_t blockBytes = textureLevelBytes(format, 1, 1);
    std::vector<std::uint8_t> result(textureLevelBytes(format, width, height));
    bc7enc_compress_block_params params;
    bc7enc_compress_block_params_init(&params);
    if (!perceptual) {
        bc7enc_compress_block_params_init_linear_weights(&params);
    }

    const auto encodeRow = [&](int row) {
        std::array<std::uint8_t, kBlockPixels * kChannels> block{};
        for (int column = 0; column < blocksWide; ++column) {
            // Блок у края мипа (сторона меньше 4) добирается крайними пикселями.
            for (int y = 0; y < rhi::kBlockSize; ++y) {
                for (int x = 0; x < rhi::kBlockSize; ++x) {
                    const int sx = std::min(column * rhi::kBlockSize + x, width - 1);
                    const int sy = std::min(row * rhi::kBlockSize + y, height - 1);
                    std::memcpy(
                        block.data() + (y * rhi::kBlockSize + x) * kChannels,
                        rgba.data() + static_cast<std::size_t>((sy * width + sx) * kChannels),
                        kChannels
                    );
                }
            }
            std::uint8_t* out = result.data() + static_cast<std::size_t>(row * blocksWide + column) * blockBytes;
            switch (format) {
            case PixelFormat::Bc7: bc7enc_compress_block(out, block.data(), &params); break;
            case PixelFormat::Bc5: rgbcx::encode_bc5_hq(out, block.data(), kRed, kGreen, kChannels); break;
            case PixelFormat::Bc4: rgbcx::encode_bc4_hq(out, block.data() + kRed, kChannels); break;
            case PixelFormat::Rgba8:
            case PixelFormat::Rgba16Float: break;
            }
        }
    };

    const int workers = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, blocksHigh);
    std::vector<std::jthread> threads;
    for (int w = 1; w < workers; ++w) {
        threads.emplace_back([&, w] {
            for (int row = w; row < blocksHigh; row += workers) {
                encodeRow(row);
            }
        });
    }
    for (int row = 0; row < blocksHigh; row += workers) {
        encodeRow(row);
    }
    // Потоки пишут в result: дождаться их до того, как его отдать.
    threads.clear();

    return result;
}

} // namespace

void prepareTexture(TextureData& texture, TextureUsage usage, bool compressed)
{
    if (texture.width <= 0 || texture.height <= 0 || texture.mipLevels != 1 || isCompressed(texture.format)) {
        return;
    }
    if (usage != TextureUsage::Color) {
        texture.sampling.colorSpace = ColorSpace::Linear;
    }
    const bool srgb = texture.sampling.colorSpace == ColorSpace::Srgb && texture.format == PixelFormat::Rgba8;
    const bool hdr = texture.format == PixelFormat::Rgba16Float;
    const bool toBlocks = compressed && !hdr;
    if (!texture.sampling.mipmaps && !toBlocks) {
        return;
    }

    std::vector<Level> levels{toLinear(texture)};
    if (texture.sampling.mipmaps) {
        while (levels.back().width > 1 || levels.back().height > 1) {
            levels.push_back(halve(levels.back(), usage, srgb));
        }
    }
    const PixelFormat format = toBlocks ? compressedFormat(usage) : texture.format;
    std::vector<std::uint8_t> pixels;
    for (std::size_t i = 0; i < levels.size(); ++i) {
        const Level& level = levels[i];
        std::vector<std::uint8_t> bytes;
        if (hdr) {
            bytes = toHalf(level);
        } else if (i == 0) {
            // Первый мип - пиксели файла без перевода туда и обратно.
            bytes = texture.pixels;
        } else {
            bytes = toRgba8(level, srgb);
        }
        if (toBlocks) {
            bytes = compress(bytes, level.width, level.height, format, srgb);
        }
        pixels.insert(pixels.end(), bytes.begin(), bytes.end());
    }
    texture.format = format;
    texture.mipLevels = static_cast<int>(levels.size());
    texture.pixels = std::move(pixels);
}

} // namespace yqlora
