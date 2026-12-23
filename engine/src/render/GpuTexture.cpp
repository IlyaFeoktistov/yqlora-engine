#include "yqlora/render/GpuTexture.hpp"

#include "yqlora/render/TextureData.hpp"
#include "yqlora/render/TextureSampler.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace yqlora {

namespace {

// Пиксели текстур по умолчанию, RGBA8, по порядку DefaultTexture.
constexpr std::uint8_t kChannelMax = 255;
constexpr std::uint8_t kChannelHalf = 128;
constexpr std::array<std::array<std::uint8_t, 4>, std::size(EnumNames<DefaultTexture>::names)> kDefaultPixels{{
    {kChannelMax, kChannelMax, kChannelMax, kChannelMax},
    {0, 0, 0, kChannelMax},
    // Нормаль (0, 0, 1) в касательном пространстве.
    {kChannelHalf, kChannelHalf, kChannelMax, kChannelMax},
}};

} // namespace

rhi::Format gpuTextureFormat(const TextureData& texture)
{
    const bool srgb = texture.sampling.colorSpace == ColorSpace::Srgb;
    switch (texture.format) {
    case PixelFormat::Rgba16Float: return rhi::Format::Rgba16Float;
    case PixelFormat::Bc7: return srgb ? rhi::Format::Bc7Srgb : rhi::Format::Bc7;
    case PixelFormat::Bc5: return rhi::Format::Bc5;
    case PixelFormat::Bc4: return rhi::Format::Bc4;
    case PixelFormat::Rgba8: break;
    }

    return srgb ? rhi::Format::Rgba8Srgb : rhi::Format::Rgba8;
}

bool deviceReads(const rhi::DeviceLimits& limits, PixelFormat format)
{
    switch (format) {
    case PixelFormat::Bc7: return limits.bc7;
    case PixelFormat::Bc5:
    case PixelFormat::Bc4: return limits.bc4bc5;
    case PixelFormat::Rgba8:
    case PixelFormat::Rgba16Float: return true;
    }

    return false;
}

GpuTextureCache::GpuTextureCache(rhi::Device& device)
    : m_device(device)
{
    for (std::size_t i = 0; i < m_defaults.size(); ++i) {
        // Данные, а не цвет: декодировать из sRGB нечего.
        m_defaults[i] = device.createTexture(
            {.format = rhi::Format::Rgba8},
            std::as_bytes(std::span(kDefaultPixels[i]))
        );
    }
}

const rhi::Texture& GpuTextureCache::texture(const FrameTexture& texture)
{
    if (!texture.data) {
        return *m_defaults[static_cast<std::size_t>(texture.fallback)];
    }
    return m_textures.get(texture.id, texture.revision, [&] {
        // Формат, которого устройство не читает, распаковывается здесь, один
        // раз на ревизию: игра идёт, только памяти больше.
        std::optional<TextureData> unpacked;
        if (!deviceReads(m_device.limits(), texture.data->format)) {
            unpacked = decompressed(*texture.data);
        }
        const TextureData& data = unpacked ? *unpacked : *texture.data;

        return m_device.createTexture(
            {.width = data.width,
             .height = data.height,
             .format = gpuTextureFormat(data),
             .mipmaps = data.sampling.mipmaps,
             .mipsInPixels = data.mipLevels > 1},
            std::as_bytes(std::span(data.pixels))
        );
    });
}

const rhi::Sampler& GpuTextureCache::sampler(const FrameTexture& texture)
{
    const rhi::SamplerDesc desc = texture.data ? samplerDesc(texture.data->sampling) : rhi::SamplerDesc{};
    std::unique_ptr<rhi::Sampler>& sampler = m_samplers[{desc.filter, desc.wrap, desc.mipmaps}];
    if (!sampler) {
        sampler = m_device.createSampler(desc);
    }

    return *sampler;
}

} // namespace yqlora
