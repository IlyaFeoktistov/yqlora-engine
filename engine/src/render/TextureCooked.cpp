#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

// 2: мипы и сжатые форматы.
constexpr std::uint32_t kTextureVersion = 2;

void writeTexture(const TextureData& texture, ByteWriter& out)
{
    out.write(static_cast<std::int32_t>(texture.width));
    out.write(static_cast<std::int32_t>(texture.height));
    out.write(texture.format);
    out.write(static_cast<std::int32_t>(texture.mipLevels));
    out.writeArray(std::span<const std::uint8_t>(texture.pixels));
    // По полю: у структуры есть байты выравнивания, а файл должен зависеть
    // только от данных.
    out.write(texture.sampling.colorSpace);
    out.write(texture.sampling.filter);
    out.write(texture.sampling.wrap);
    out.write(texture.sampling.mipmaps);
    out.write(texture.slice);
}

void readTexture(ByteReader& in, TextureData& texture)
{
    texture.width = in.read<std::int32_t>();
    texture.height = in.read<std::int32_t>();
    texture.format = in.read<PixelFormat>();
    texture.mipLevels = in.read<std::int32_t>();
    texture.pixels = in.readArray<std::uint8_t>();
    texture.sampling.colorSpace = in.read<ColorSpace>();
    texture.sampling.filter = in.read<TextureFilter>();
    texture.sampling.wrap = in.read<TextureWrap>();
    texture.sampling.mipmaps = in.read<bool>();
    texture.slice = in.read<SliceBorders>();
}

} // namespace

CookedFormat textureCookedFormat()
{
    return cookedFormat<TextureData, writeTexture, readTexture>(kTextureVersion);
}

} // namespace yqlora
