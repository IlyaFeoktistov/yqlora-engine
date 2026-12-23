#pragma once

#include <cstddef>
#include <string_view>

namespace yqlora {

// Символ Unicode и сколько байтов UTF-8 он занял.
struct DecodedChar {
    char32_t code = 0;
    std::size_t length = 1;
};

// Замена испорченного UTF-8: один байт - один такой символ.
inline constexpr char32_t kReplacementChar = 0xFFFD;

// Символ, с которого начинается text (не пустой). Неверная или обрезанная
// последовательность даёт kReplacementChar длиной в байт.
constexpr DecodedChar decodeUtf8(std::string_view text)
{
    const auto byte = [&](std::size_t i) {
        return static_cast<unsigned char>(text[i]);
    };
    const unsigned char first = byte(0);
    if (first < 0x80) {
        return {first, 1};
    }
    std::size_t length = 0;
    char32_t code = 0;
    if ((first & 0xE0) == 0xC0) {
        length = 2;
        code = first & 0x1F;
    } else if ((first & 0xF0) == 0xE0) {
        length = 3;
        code = first & 0x0F;
    } else if ((first & 0xF8) == 0xF0) {
        length = 4;
        code = first & 0x07;
    } else {
        return {kReplacementChar, 1};
    }
    if (text.size() < length) {
        return {kReplacementChar, 1};
    }
    for (std::size_t i = 1; i < length; ++i) {
        if ((byte(i) & 0xC0) != 0x80) {
            return {kReplacementChar, 1};
        }
        code = (code << 6) | (byte(i) & 0x3F);
    }

    return {code, length};
}

} // namespace yqlora
