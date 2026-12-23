#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace yqlora {

// Как хранятся цвета текстуры. Цвет (альбедо, иконки) - sRGB: при чтении в
// шейдере он переводится в линейный. Данные (нормали, шероховатость,
// металличность) - Linear, их числа не переводятся.
enum class ColorSpace {
    Srgb,
    Linear,
};

enum class TextureFilter {
    Linear,
    Nearest, // пиксельная графика
};

enum class TextureWrap {
    Repeat,
    Clamp,
    Mirror,
};

// Как текстуру читать: настройки импорта, а не свойства материала.
struct TextureSampling {
    ColorSpace colorSpace = ColorSpace::Srgb;
    TextureFilter filter = TextureFilter::Linear;
    TextureWrap wrap = TextureWrap::Repeat;
    bool mipmaps = true;

    bool operator==(const TextureSampling&) const = default;
};

// Границы разреза картинки на девять частей, в пикселях от каждого края:
// углы рисуются как есть, края тянутся вдоль своей стороны, середина - в
// обе стороны. Нули - картинка тянется целиком. Так рисуют фоны кнопок и
// панелей интерфейса игрока любого размера из одной небольшой картинки.
struct SliceBorders {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    bool empty() const
    {
        return left == 0 && top == 0 && right == 0 && bottom == 0;
    }

    bool operator==(const SliceBorders&) const = default;
};

// Как лежат пиксели TextureData.
enum class PixelFormat {
    // По байту на канал; цвет или данные, см. ColorSpace.
    Rgba8,
    // Половинные float по каналу, линейные: HDR-картинки (.hdr), яркость
    // может быть больше 1.
    Rgba16Float,
    // Сжатые блоками 4 x 4 (подготовка текстур, TextureUsage): цвет или
    // данные RGBA (BC7), карта нормалей XY (BC5), один канал (BC4).
    // Шейдер читает BC5 как (x, y, 0, 1), BC4 как (r, 0, 0, 1).
    Bc7,
    Bc5,
    Bc4,
};

// Картинка на стороне CPU: RGBA, строки сверху вниз. Так же, как uv0 в
// glTF: (0, 0) - левый верхний угол.
struct TextureData {
    static constexpr std::string_view kResourceKind = kinds::kTexture;

    int width = 0;
    int height = 0;
    PixelFormat format = PixelFormat::Rgba8;
    // Сколько мипов в pixels: 1 - только полный размер (мипы, если они
    // нужны, строит видеокарта), иначе полная цепочка до 1 x 1.
    int mipLevels = 1;
    // Плотно, без выравнивания строк, в формате format; мипы подряд, от
    // полного размера.
    std::vector<std::uint8_t> pixels{};
    TextureSampling sampling{};
    SliceBorders slice{};
};

// Формат сжат блоками 4 x 4.
YQLORA_API bool isCompressed(PixelFormat format);

// Размер мипа width x height формата format в байтах.
YQLORA_API std::size_t textureLevelBytes(PixelFormat format, int width, int height);

// Пиксели мипа level (0 - полный размер); пусто, если такого нет.
YQLORA_API std::span<const std::uint8_t> textureLevel(const TextureData& texture, int level);

// Сжатая текстура, распакованная в RGBA8 со всеми мипами, - для устройства,
// которое формат не читает. Каналы как у чтения сжатой в шейдере: BC5 -
// (x, y, 0, 1), BC4 - (r, 0, 0, 1). Несжатая отдаётся как есть.
YQLORA_API TextureData decompressed(const TextureData& texture);

// Пиксели первого мипа для показа человеку (превью, иконка окна): RGBA8 в
// sRGB. HDR обрезается до 1 и кодируется в sRGB; один канал (BC4) - серым.
YQLORA_API std::vector<std::uint8_t> displayPixels(const TextureData& texture);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ColorSpace, "sRGB", "Linear")
YQLORA_ENUM_NAMES(yqlora::TextureFilter, "Linear", "Nearest")
YQLORA_ENUM_NAMES(yqlora::TextureWrap, "Repeat", "Clamp", "Mirror")
