#include "yqlora/import/HeightImage.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"

#include <miniz.h>
#include <stb_image.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <format>
#include <memory>

namespace yqlora {

namespace {

// Начало любого PNG и его блоки (спецификация PNG, раздел 5).
constexpr std::array<std::uint8_t, 8> kPngSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr std::uint8_t kPngBitDepth = 16;
constexpr std::uint8_t kPngWeightBitDepth = 8;
constexpr std::uint8_t kPngGrayscale = 0;
// Фильтр строки Up: разность с той же точкой строки выше. Карты высот
// гладкие, разности малы и жмутся лучше самих высот.
constexpr std::uint8_t kPngFilterUp = 2;
constexpr int kPngCompressionLevel = 6;
constexpr int kGray = 1;
constexpr int kBitsPerByte = 8;
constexpr std::uint16_t kByteMask = 0xFF;

struct StbDeleter {
    void operator()(void* pixels) const
    {
        stbi_image_free(pixels);
    }
};

std::string lowered(std::string_view text)
{
    std::string result(text);
    std::ranges::transform(result, result.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    return result;
}

bool isRaw(std::string_view extension)
{
    return extension == kHeightImageRawExtension || extension == kHeightImageR16Extension;
}

void appendBigEndian(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= kBitsPerByte) {
        out.push_back(static_cast<std::uint8_t>(value >> static_cast<unsigned>(shift)));
    }
}

void appendChunk(std::vector<std::uint8_t>& out, std::string_view type, std::span<const std::uint8_t> data)
{
    appendBigEndian(out, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = out.size();
    out.insert(out.end(), type.begin(), type.end());
    out.insert(out.end(), data.begin(), data.end());
    const auto crc = static_cast<std::uint32_t>(mz_crc32(MZ_CRC32_INIT, out.data() + start, out.size() - start));
    appendBigEndian(out, crc);
}

// PNG в оттенках серого из строк точек сверху вниз (rowBytes байт в строке,
// многобайтовые точки - старший байт первым).
std::vector<std::uint8_t> greyPngBytes(
    int width,
    int height,
    std::uint8_t bitDepth,
    std::size_t rowBytes,
    std::span<const std::uint8_t> pixels
)
{
    std::vector<std::uint8_t> rows;
    rows.reserve((rowBytes + 1) * static_cast<std::size_t>(height));
    for (int y = 0; y < height; ++y) {
        rows.push_back(kPngFilterUp);
        const std::size_t start = static_cast<std::size_t>(y) * rowBytes;
        for (std::size_t i = 0; i < rowBytes; ++i) {
            const std::uint8_t above = y > 0 ? pixels[start - rowBytes + i] : std::uint8_t{0};
            rows.push_back(static_cast<std::uint8_t>(pixels[start + i] - above));
        }
    }
    mz_ulong packedSize = mz_compressBound(static_cast<mz_ulong>(rows.size()));
    std::vector<std::uint8_t> packed(packedSize);
    if (mz_compress2(packed.data(), &packedSize, rows.data(), static_cast<mz_ulong>(rows.size()), kPngCompressionLevel)
        != MZ_OK) {
        return {};
    }
    packed.resize(packedSize);

    std::vector<std::uint8_t> header;
    appendBigEndian(header, static_cast<std::uint32_t>(width));
    appendBigEndian(header, static_cast<std::uint32_t>(height));
    // Глубина, вид цвета, сжатие, фильтры и чересстрочность (два последних
    // и сжатие - единственные определённые, 0).
    header.insert(header.end(), {bitDepth, kPngGrayscale, 0, 0, 0});
    std::vector<std::uint8_t> out(kPngSignature.begin(), kPngSignature.end());
    appendChunk(out, "IHDR", header);
    appendChunk(out, "IDAT", packed);
    appendChunk(out, "IEND", {});

    return out;
}

std::vector<std::uint8_t> pngBytes(const HeightImage& image)
{
    const auto rowBytes = static_cast<std::size_t>(image.width) * sizeof(std::uint16_t);
    std::vector<std::uint8_t> pixels;
    pixels.reserve(rowBytes * static_cast<std::size_t>(image.height));
    for (const std::uint16_t value : image.values) {
        pixels.push_back(static_cast<std::uint8_t>(value >> kBitsPerByte));
        pixels.push_back(static_cast<std::uint8_t>(value & kByteMask));
    }

    return greyPngBytes(image.width, image.height, kPngBitDepth, rowBytes, pixels);
}

std::optional<HeightImage> pngFromBytes(std::span<const std::uint8_t> bytes, std::string& error)
{
    HeightImage image;
    int channels = 0;
    const std::unique_ptr<stbi_us, StbDeleter> pixels(stbi_load_16_from_memory(
        bytes.data(),
        static_cast<int>(bytes.size()),
        &image.width,
        &image.height,
        &channels,
        kGray
    ));
    if (!pixels) {
        error = std::format("the PNG is not readable: {}", stbi_failure_reason());

        return std::nullopt;
    }
    image.values.assign(pixels.get(), pixels.get() + static_cast<std::size_t>(image.width * image.height));

    return image;
}

std::optional<HeightImage> rawFromBytes(std::span<const std::uint8_t> bytes, std::string& error)
{
    const std::size_t count = bytes.size() / sizeof(std::uint16_t);
    const auto side = static_cast<int>(std::lround(std::sqrt(static_cast<double>(count))));
    if (bytes.size() % sizeof(std::uint16_t) != 0
        || static_cast<std::size_t>(side) * static_cast<std::size_t>(side) != count || side == 0) {
        error = "a RAW height map is a square of 16-bit numbers; the file length is not one";

        return std::nullopt;
    }
    HeightImage image{side, side, std::vector<std::uint16_t>(count)};
    std::memcpy(image.values.data(), bytes.data(), count * sizeof(std::uint16_t));

    return image;
}

} // namespace

std::optional<HeightImage> heightImageFromBytes(
    std::span<const std::uint8_t> bytes,
    std::string_view extension,
    std::string& error
)
{
    const std::string kind = lowered(extension);
    if (kind == kHeightImagePngExtension) {
        return pngFromBytes(bytes, error);
    }
    if (isRaw(kind)) {
        return rawFromBytes(bytes, error);
    }
    error = std::format("'{}' is not a height map format: PNG, RAW or R16", extension);

    return std::nullopt;
}

std::optional<HeightImage> readHeightImage(const std::filesystem::path& file, std::string& error)
{
    const auto text = platform::readFile(file);
    if (!text) {
        error = std::format("'{}' is not readable", toUtf8(file));

        return std::nullopt;
    }

    return heightImageFromBytes(
        {reinterpret_cast<const std::uint8_t*>(text->data()), text->size()},
        toUtf8(file.extension()),
        error
    );
}

std::vector<std::uint8_t> heightImageBytes(const HeightImage& image, std::string_view extension)
{
    const std::string kind = lowered(extension);
    if (kind == kHeightImagePngExtension) {
        return pngBytes(image);
    }
    if (isRaw(kind)) {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(image.values.data());

        return {bytes, bytes + image.values.size() * sizeof(std::uint16_t)};
    }

    return {};
}

bool writeHeightImage(const std::filesystem::path& file, const HeightImage& image)
{
    const std::vector<std::uint8_t> bytes = heightImageBytes(image, toUtf8(file.extension()));

    return !bytes.empty()
           && platform::writeFileAtomically(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

std::optional<WeightImage> weightImageFromBytes(std::span<const std::uint8_t> bytes, std::string& error)
{
    WeightImage image;
    int channels = 0;
    const std::unique_ptr<stbi_uc, StbDeleter> pixels(stbi_load_from_memory(
        bytes.data(),
        static_cast<int>(bytes.size()),
        &image.width,
        &image.height,
        &channels,
        kGray
    ));
    if (!pixels) {
        error = std::format("the PNG is not readable: {}", stbi_failure_reason());

        return std::nullopt;
    }
    image.values.assign(pixels.get(), pixels.get() + static_cast<std::size_t>(image.width * image.height));

    return image;
}

std::optional<WeightImage> readWeightImage(const std::filesystem::path& file, std::string& error)
{
    const auto text = platform::readFile(file);
    if (!text) {
        error = std::format("'{}' is not readable", toUtf8(file));

        return std::nullopt;
    }

    return weightImageFromBytes({reinterpret_cast<const std::uint8_t*>(text->data()), text->size()}, error);
}

std::vector<std::uint8_t> weightImageBytes(const WeightImage& image)
{
    return greyPngBytes(
        image.width,
        image.height,
        kPngWeightBitDepth,
        static_cast<std::size_t>(image.width),
        image.values
    );
}

bool writeWeightImage(const std::filesystem::path& file, const WeightImage& image)
{
    const std::vector<std::uint8_t> bytes = weightImageBytes(image);

    return !bytes.empty()
           && platform::writeFileAtomically(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

} // namespace yqlora
