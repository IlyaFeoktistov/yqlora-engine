#include "yqlora/text/TextMarkup.hpp"

#include <charconv>
#include <cstdint>

namespace yqlora {

namespace {

constexpr std::string_view kColorOpen = "color=";
constexpr std::string_view kSizeOpen = "size=";
constexpr std::string_view kColorClose = "/color";
constexpr std::string_view kSizeClose = "/size";
constexpr char kHexPrefix = '#';
constexpr std::size_t kRgbDigits = 6;
constexpr std::size_t kRgbaDigits = 8;
constexpr int kHexBase = 16;
constexpr float kMaxByte = 255.0f;

std::optional<Vec4> parseColor(std::string_view value)
{
    if (value.empty() || value.front() != kHexPrefix) {
        return std::nullopt;
    }
    value.remove_prefix(1);
    if (value.size() != kRgbDigits && value.size() != kRgbaDigits) {
        return std::nullopt;
    }
    Vec4 color(1.0f);
    for (std::size_t channel = 0; channel * 2 < value.size(); ++channel) {
        unsigned int byte = 0;
        const char* begin = value.data() + channel * 2;
        const auto [end, error] = std::from_chars(begin, begin + 2, byte, kHexBase);
        if (error != std::errc{} || end != begin + 2) {
            return std::nullopt;
        }
        color[static_cast<int>(channel)] = static_cast<float>(byte) / kMaxByte;
    }

    return color;
}

std::optional<float> parseSize(std::string_view value)
{
    float size = 0.0f;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), size);
    if (error != std::errc{} || end != value.data() + value.size() || size <= 0.0f) {
        return std::nullopt;
    }

    return size;
}

// Вид текста под открытыми тегами: стеки, последний действует.
struct Style {
    std::vector<Vec4> colors;
    std::vector<float> sizes;

    std::optional<Vec4> color() const
    {
        return colors.empty() ? std::nullopt : std::optional(colors.back());
    }

    std::optional<float> size() const
    {
        return sizes.empty() ? std::nullopt : std::optional(sizes.back());
    }
};

// Тег body (без скобок) меняет style; false - это не тег.
bool applyTag(std::string_view body, Style& style)
{
    if (body.starts_with(kColorOpen)) {
        const auto color = parseColor(body.substr(kColorOpen.size()));
        if (color) {
            style.colors.push_back(*color);
        }

        return color.has_value();
    }
    if (body.starts_with(kSizeOpen)) {
        const auto size = parseSize(body.substr(kSizeOpen.size()));
        if (size) {
            style.sizes.push_back(*size);
        }

        return size.has_value();
    }
    if (body == kColorClose && !style.colors.empty()) {
        style.colors.pop_back();

        return true;
    }
    if (body == kSizeClose && !style.sizes.empty()) {
        style.sizes.pop_back();

        return true;
    }

    return false;
}

} // namespace

MarkedText plainText(std::string_view text)
{
    return {.text = std::string(text), .spans = {{.begin = 0, .end = text.size(), .color = {}, .size = {}}}};
}

MarkedText parseMarkup(std::string_view text)
{
    MarkedText result;
    Style style;
    const auto closeSpan = [&] {
        const std::size_t begin = result.spans.empty() ? 0 : result.spans.back().end;
        if (result.text.size() > begin) {
            result.spans.push_back(
                {.begin = begin, .end = result.text.size(), .color = style.color(), .size = style.size()}
            );
        }
    };
    std::size_t i = 0;
    while (i < text.size()) {
        if (text[i] != '[') {
            result.text.push_back(text[i++]);
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '[') {
            result.text.push_back('[');
            i += 2;
            continue;
        }
        const std::size_t close = text.find(']', i);
        if (close == std::string_view::npos) {
            result.text.push_back(text[i++]);
            continue;
        }
        const std::string_view body = text.substr(i + 1, close - i - 1);
        Style next = style;
        if (!applyTag(body, next)) {
            result.text.push_back(text[i++]);
            continue;
        }
        closeSpan();
        style = std::move(next);
        i = close + 1;
    }
    closeSpan();
    if (result.spans.empty()) {
        result.spans.push_back({});
    }

    return result;
}

} // namespace yqlora
