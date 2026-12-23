#pragma once

#include <yqlora/render/TextureData.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace yqlora::test {

// Ошибка канала BC7 у небольших блоков: даже у одноцветного альфа 255
// может стать 254.
inline constexpr int kBc7Tolerance = 4;

// Первый мип текстуры в RGBA8, сжатый - распакованным.
inline std::vector<std::uint8_t> firstPixels(const TextureData& texture)
{
    const TextureData unpacked = decompressed(texture);
    const auto level = textureLevel(unpacked, 0);

    return {level.begin(), level.end()};
}

// Каналы равны с точностью до tolerance: сжатие блоками меняет цвет в
// пределах своей ошибки.
inline bool nearPixels(
    const std::vector<std::uint8_t>& actual,
    const std::vector<std::uint8_t>& expected,
    int tolerance
)
{
    return actual.size() == expected.size()
           && std::ranges::equal(actual, expected, [&](std::uint8_t a, std::uint8_t b) {
                  return std::abs(int(a) - int(b)) <= tolerance;
              });
}

} // namespace yqlora::test
