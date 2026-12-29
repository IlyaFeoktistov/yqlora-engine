#pragma once

#include "yqlora/import/ImportExport.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Карты высот других программ: 16-битный PNG в оттенках серого и RAW -
// голые 16-битные числа little-endian, квадрат (сторона - из длины файла).
inline constexpr std::string_view kHeightImagePngExtension = ".png";
inline constexpr std::string_view kHeightImageRawExtension = ".raw";
inline constexpr std::string_view kHeightImageR16Extension = ".r16";

// Карта высот: строки сверху вниз, 0 - самое низкое, 65535 - самое высокое.
struct HeightImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint16_t> values;

    bool operator==(const HeightImage&) const = default;
};

// Формат по расширению (.png, .raw, .r16). PNG с 8 битами растягивается на
// 16, цветной сводится к яркости. nullopt и причина в error, если формат не
// тот или файл не читается.
YQLORA_IMPORT_API std::optional<HeightImage> heightImageFromBytes(
    std::span<const std::uint8_t> bytes,
    std::string_view extension,
    std::string& error
);
YQLORA_IMPORT_API std::optional<HeightImage> readHeightImage(const std::filesystem::path& file, std::string& error);

// Байты файла формата extension; пусто, если формат не тот.
YQLORA_IMPORT_API std::vector<std::uint8_t> heightImageBytes(const HeightImage& image, std::string_view extension);
// Атомарно (platform::writeFileAtomically); формат по расширению.
YQLORA_IMPORT_API bool writeHeightImage(const std::filesystem::path& file, const HeightImage& image);

// Карта весов слоя других программ: PNG в оттенках серого, 8 бит (16-битный
// и цветной сводятся к 8-битной яркости), строки сверху вниз, 0 - слоя нет,
// 255 - только он.
struct WeightImage {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> values;

    bool operator==(const WeightImage&) const = default;
};

YQLORA_IMPORT_API std::optional<WeightImage> weightImageFromBytes(
    std::span<const std::uint8_t> bytes,
    std::string& error
);
YQLORA_IMPORT_API std::optional<WeightImage> readWeightImage(const std::filesystem::path& file, std::string& error);
// 8-битный PNG.
YQLORA_IMPORT_API std::vector<std::uint8_t> weightImageBytes(const WeightImage& image);
YQLORA_IMPORT_API bool writeWeightImage(const std::filesystem::path& file, const WeightImage& image);

} // namespace yqlora
