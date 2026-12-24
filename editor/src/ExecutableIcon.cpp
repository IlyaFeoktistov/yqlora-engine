#include "yqlora/editor/ExecutableIcon.hpp"

#include <algorithm>
#include <cmath>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace yqlora::editor {

namespace {

constexpr int kChannels = 4;
constexpr int kAlpha = 3;
constexpr float kMaxByte = 255.0f;
// BITMAPINFOHEADER: 40 байт, 32 бита на пиксель без сжатия (BI_RGB = 0).
constexpr std::uint32_t kBitmapHeaderSize = 40;
constexpr std::uint16_t kBitsPerPixel = 32;
constexpr std::uint16_t kPlanes = 1;
// Каталог значка: заголовок (зарезервировано, тип 1 - значок, число) и
// записи по 14 байт; сторона 256 пишется как 0.
constexpr std::uint16_t kIconType = 1;
constexpr int kLargestByteSide = 256;
// Строки маски выровнены по 32 битам.
constexpr int kMaskRowAlignBits = 32;
#if defined(_WIN32)
// ID первого RT_ICON и каталога значка в программе.
constexpr std::uint16_t kFirstIconId = 1;
// Типы ресурсов RT_ICON и RT_GROUP_ICON числами: макросы Windows без UNICODE
// - строки char, а ресурсы пишутся W-функциями.
constexpr WORD kIconResourceType = 3;
constexpr WORD kIconGroupResourceType = 14;
#endif

template <typename T>
void put(std::vector<std::uint8_t>& out, T value)
{
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.push_back(static_cast<std::uint8_t>((static_cast<std::uint64_t>(value) >> (i * 8)) & 0xFF));
    }
}

} // namespace

IconPicture scaledIcon(const IconPicture& picture, int size)
{
    IconPicture square{size, size, std::vector<std::uint8_t>(static_cast<std::size_t>(size * size * kChannels))};
    const float stepX = static_cast<float>(picture.width) / static_cast<float>(size);
    const float stepY = static_cast<float>(picture.height) / static_cast<float>(size);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            // Пиксели исходной картинки под этим пикселем: хотя бы один.
            const int left = static_cast<int>(std::floor(static_cast<float>(x) * stepX));
            const int top = static_cast<int>(std::floor(static_cast<float>(y) * stepY));
            const int right = std::max(left + 1, static_cast<int>(std::ceil(static_cast<float>(x + 1) * stepX)));
            const int bottom = std::max(top + 1, static_cast<int>(std::ceil(static_cast<float>(y + 1) * stepY)));
            float color[3] = {0.0f, 0.0f, 0.0f};
            float alpha = 0.0f;
            int count = 0;
            for (int sy = top; sy < std::min(bottom, picture.height); ++sy) {
                for (int sx = left; sx < std::min(right, picture.width); ++sx) {
                    const std::uint8_t*
                        source = &picture.pixels[static_cast<std::size_t>((sy * picture.width + sx) * kChannels)];
                    const float weight = static_cast<float>(source[kAlpha]) / kMaxByte;
                    for (int c = 0; c < 3; ++c) {
                        color[c] += static_cast<float>(source[c]) * weight;
                    }
                    alpha += weight;
                    ++count;
                }
            }
            std::uint8_t* target = &square.pixels[static_cast<std::size_t>((y * size + x) * kChannels)];
            for (int c = 0; c < 3; ++c) {
                target[c] = alpha > 0.0f ? static_cast<std::uint8_t>(std::lround(color[c] / alpha)) : 0;
            }
            target[kAlpha] = count > 0
                                 ? static_cast<std::uint8_t>(std::lround(alpha / static_cast<float>(count) * kMaxByte))
                                 : 0;
        }
    }

    return square;
}

std::vector<std::uint8_t> iconResource(const IconPicture& square)
{
    const int side = square.width;
    const int maskRowBytes = (side + kMaskRowAlignBits - 1) / kMaskRowAlignBits * (kMaskRowAlignBits / 8);
    const auto colorBytes = static_cast<std::uint32_t>(side * side * kChannels);
    const auto maskBytes = static_cast<std::uint32_t>(maskRowBytes * side);
    std::vector<std::uint8_t> out;
    out.reserve(kBitmapHeaderSize + colorBytes + maskBytes);
    put<std::uint32_t>(out, kBitmapHeaderSize);
    put<std::int32_t>(out, side);
    // Высота - цвет и маска вместе.
    put<std::int32_t>(out, side * 2);
    put<std::uint16_t>(out, kPlanes);
    put<std::uint16_t>(out, kBitsPerPixel);
    put<std::uint32_t>(out, 0);
    put<std::uint32_t>(out, colorBytes + maskBytes);
    for (int i = 0; i < 4; ++i) {
        put<std::uint32_t>(out, 0);
    }
    for (int y = side - 1; y >= 0; --y) {
        for (int x = 0; x < side; ++x) {
            const std::uint8_t* pixel = &square.pixels[static_cast<std::size_t>((y * side + x) * kChannels)];
            out.push_back(pixel[2]);
            out.push_back(pixel[1]);
            out.push_back(pixel[0]);
            out.push_back(pixel[kAlpha]);
        }
    }
    out.resize(out.size() + maskBytes, 0);

    return out;
}

std::vector<std::uint8_t> iconGroupResource(std::span<const std::size_t> imageBytes, std::uint16_t firstId)
{
    std::vector<std::uint8_t> out;
    put<std::uint16_t>(out, 0);
    put<std::uint16_t>(out, kIconType);
    put<std::uint16_t>(out, static_cast<std::uint16_t>(imageBytes.size()));
    for (std::size_t i = 0; i < imageBytes.size(); ++i) {
        const int side = kIconSizes[i];
        const auto byteSide = static_cast<std::uint8_t>(side >= kLargestByteSide ? 0 : side);
        put<std::uint8_t>(out, byteSide);
        put<std::uint8_t>(out, byteSide);
        put<std::uint8_t>(out, 0);
        put<std::uint8_t>(out, 0);
        put<std::uint16_t>(out, kPlanes);
        put<std::uint16_t>(out, kBitsPerPixel);
        put<std::uint32_t>(out, static_cast<std::uint32_t>(imageBytes[i]));
        put<std::uint16_t>(out, static_cast<std::uint16_t>(firstId + i));
    }

    return out;
}

bool setExecutableIcon(const std::filesystem::path& executable, const IconPicture& picture, std::string& error)
{
#if defined(_WIN32)
    std::vector<std::vector<std::uint8_t>> images;
    std::vector<std::size_t> sizes;
    for (const int side : kIconSizes) {
        images.push_back(iconResource(scaledIcon(picture, side)));
        sizes.push_back(images.back().size());
    }
    std::vector<std::uint8_t> group = iconGroupResource(sizes, kFirstIconId);
    HANDLE update = BeginUpdateResourceW(executable.c_str(), FALSE);
    if (!update) {
        error = "cannot open the program for its icon (error " + std::to_string(GetLastError()) + ")";

        return false;
    }
    const WORD language = MAKELANGID(LANG_NEUTRAL, SUBLANG_NEUTRAL);
    bool written = true;
    for (std::size_t i = 0; i < images.size() && written; ++i) {
        written = UpdateResourceW(
                      update,
                      MAKEINTRESOURCEW(kIconResourceType),
                      MAKEINTRESOURCEW(kFirstIconId + i),
                      language,
                      images[i].data(),
                      static_cast<DWORD>(images[i].size())
                  )
                  != FALSE;
    }
    written = written
              && UpdateResourceW(
                     update,
                     MAKEINTRESOURCEW(kIconGroupResourceType),
                     MAKEINTRESOURCEW(kFirstIconId),
                     language,
                     group.data(),
                     static_cast<DWORD>(group.size())
                 ) != FALSE;
    // Не записалось - изменения отбрасываются, программа остаётся как была.
    if (!EndUpdateResourceW(update, written ? FALSE : TRUE) || !written) {
        error = "cannot write the icon into the program (error " + std::to_string(GetLastError()) + ")";

        return false;
    }

    return true;
#else
    (void)executable;
    (void)picture;
    (void)error;

    return true;
#endif
}

} // namespace yqlora::editor
