#include "yqlora/noise/NoiseTexture.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/reflection/PropertyJson.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <thread>
#include <vector>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstNoiseTextureVersion = 1;
constexpr std::array<Migration, 0> kNoiseTextureMigrations{};
constexpr FileFormat kNoiseTextureFormat{"NoiseTexture", kFirstNoiseTextureVersion, kNoiseTextureMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kNoiseTextureFileExtension};
constexpr std::string_view kNoiseField = "noise";
constexpr std::string_view kSettingsField = "settings";
constexpr float kByteMax = 255.0f;
constexpr int kRgbaChannels = 4;
// Минимум и максимум ближе этого - шум ровный, растягивать нечего.
constexpr float kFlatRange = 1e-6f;

// Значения сетки width x height, строка за строкой.
struct Field {
    int width = 0;
    int height = 0;
    std::vector<float> values;

    float& at(int x, int y)
    {
        return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }

    float at(int x, int y) const
    {
        return values[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
    }
};

// Строки [0, rows) делятся между потоками поровну.
template <typename RowWork>
void forEachRow(int rows, const RowWork& work)
{
    const int workers = std::clamp(static_cast<int>(std::thread::hardware_concurrency()), 1, std::max(rows, 1));
    std::vector<std::jthread> threads;
    threads.reserve(static_cast<std::size_t>(workers));
    for (int w = 0; w < workers; ++w) {
        threads.emplace_back([&, w] {
            for (int y = w; y < rows; y += workers) {
                work(y);
            }
        });
    }
}

Field sampleField(const Noise& noise, int width, int height)
{
    Field field{width, height, std::vector<float>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height))};
    forEachRow(height, [&](int y) {
        for (int x = 0; x < width; ++x) {
            field.at(x, y) = noise.sample(static_cast<float>(x), static_cast<float>(y));
        }
    });

    return field;
}

// Картинка width x height из большей на blendX и blendY: полоса в начале
// каждой оси смешана с продолжением за концом, поэтому последний столбец
// переходит в первый так же плавно, как соседние между собой.
Field blendSeams(const Field& large, int width, int height, int blendX, int blendY)
{
    Field columns{
        width,
        large.height,
        std::vector<float>(
            static_cast<std::size_t>(width) * large.values.size() / static_cast<std::size_t>(large.width)
        )
    };
    for (int y = 0; y < large.height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float own = large.at(x, y);
            columns.at(
                x,
                y
            ) = x < blendX ? std::lerp(large.at(x + width, y), own, static_cast<float>(x) / static_cast<float>(blendX))
                           : own;
        }
    }
    Field result{width, height, std::vector<float>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height))};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const float own = columns.at(x, y);
            result.at(
                x,
                y
            ) = y < blendY
                    ? std::lerp(columns.at(x, y + height), own, static_cast<float>(y) / static_cast<float>(blendY))
                    : own;
        }
    }

    return result;
}

// В [0, 1]: по настоящим минимуму и максимуму или из [-1, 1].
void toUnit(Field& field, bool normalize, bool invert)
{
    float lowest = std::numeric_limits<float>::max();
    float highest = std::numeric_limits<float>::lowest();
    for (const float value : field.values) {
        lowest = std::min(lowest, value);
        highest = std::max(highest, value);
    }
    const bool flat = highest - lowest < kFlatRange;
    for (float& value : field.values) {
        if (normalize) {
            value = flat ? 0.0f : (value - lowest) / (highest - lowest);
        } else {
            value = value * 0.5f + 0.5f;
        }
        if (invert) {
            value = 1.0f - value;
        }
    }
}

std::uint8_t toByte(float unit)
{
    return static_cast<std::uint8_t>(std::lround(std::clamp(unit, 0.0f, 1.0f) * kByteMax));
}

// Соседний столбец или строка: по кругу у бесшовной, у края - сама точка.
int neighbour(int index, int step, int size, bool wrap)
{
    const int next = index + step;
    if (wrap) {
        return (next + size) % size;
    }

    return std::clamp(next, 0, size - 1);
}

std::vector<std::uint8_t> colorPixels(const Field& field)
{
    std::vector<std::uint8_t> pixels;
    pixels.reserve(field.values.size() * kRgbaChannels);
    for (const float value : field.values) {
        const std::uint8_t gray = toByte(value);
        pixels.insert(pixels.end(), {gray, gray, gray, std::numeric_limits<std::uint8_t>::max()});
    }

    return pixels;
}

// Нормаль высоты разностями соседей. Строки картинки идут сверху вниз, а +Y
// карты нормалей - вверх, поэтому наклон по строкам берётся с обратным знаком.
std::vector<std::uint8_t> normalPixels(const Field& field, float strength, bool wrap)
{
    std::vector<std::uint8_t> pixels(field.values.size() * kRgbaChannels);
    forEachRow(field.height, [&](int y) {
        for (int x = 0; x < field.width; ++x) {
            const float slopeX = (field.at(neighbour(x, 1, field.width, wrap), y)
                                  - field.at(neighbour(x, -1, field.width, wrap), y))
                                 * 0.5f * strength;
            const float slopeDown = (field.at(x, neighbour(y, 1, field.height, wrap))
                                     - field.at(x, neighbour(y, -1, field.height, wrap)))
                                    * 0.5f * strength;
            const Vec3 normal = glm::normalize(Vec3(-slopeX, slopeDown, 1.0f));
            const std::size_t at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(field.width)
                                    + static_cast<std::size_t>(x))
                                   * kRgbaChannels;
            pixels[at] = toByte(normal.x * 0.5f + 0.5f);
            pixels[at + 1] = toByte(normal.y * 0.5f + 0.5f);
            pixels[at + 2] = toByte(normal.z * 0.5f + 0.5f);
            pixels[at + 3] = std::numeric_limits<std::uint8_t>::max();
        }
    });

    return pixels;
}

} // namespace

TextureData buildNoiseTexture(const NoiseTextureSettings& texture, const Noise& noise)
{
    const int width = std::clamp(texture.width, 1, kMaxNoiseTextureSize);
    const int height = std::clamp(texture.height, 1, kMaxNoiseTextureSize);
    const float blend = texture.seamless ? std::clamp(texture.seamlessBlend, 0.0f, 1.0f) : 0.0f;
    const int blendX = static_cast<int>(std::lround(static_cast<float>(width) * blend));
    const int blendY = static_cast<int>(std::lround(static_cast<float>(height) * blend));

    Field field = sampleField(noise, width + blendX, height + blendY);
    if (blendX > 0 || blendY > 0) {
        field = blendSeams(field, width, height, blendX, blendY);
    }
    toUnit(field, texture.normalize, texture.invert);

    TextureData data;
    data.width = width;
    data.height = height;
    data.format = PixelFormat::Rgba8;
    if (texture.mapType == NoiseTextureMap::NormalMap) {
        data.pixels = normalPixels(field, texture.bumpStrength, texture.seamless);
        data.sampling.colorSpace = ColorSpace::Linear;
    } else {
        data.pixels = colorPixels(field);
        data.sampling.colorSpace = texture.colorSpace;
    }

    return data;
}

std::optional<NoiseTextureSettings> noiseTextureFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kNoiseTextureFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    auto texture = recordFromJson<NoiseTextureSettings>(migrated);
    if (!texture) {
        error = "a field has a wrong value";

        return std::nullopt;
    }
    if (texture->noise.id != 0 && migrated.contains(kSettingsField)) {
        error = "the file holds both a shared noise and settings of its own";

        return std::nullopt;
    }

    return texture;
}

Json noiseTextureToJson(const NoiseTextureSettings& texture)
{
    Json document = recordToJson(texture);
    if (texture.noise.id != 0) {
        document.erase(kSettingsField);
    } else {
        document.erase(kNoiseField);
    }
    kNoiseTextureFormat.stamp(document);

    return document;
}

bool writeNoiseTextureFile(const std::filesystem::path& file, const NoiseTextureSettings& texture)
{
    return updateJsonFile(file, noiseTextureToJson(texture), {kNoiseField, kSettingsField});
}

std::span<const std::string_view> NoiseTextureLoader::extensions() const
{
    return kExtensions;
}

std::string_view NoiseTextureLoader::kind() const
{
    return TextureData::kResourceKind;
}

LoadResult NoiseTextureLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    const auto texture = noiseTextureFromJson(*json, error);
    if (!texture) {
        return loadError(std::move(error));
    }

    LoadResult result;
    NoiseSettings settings = texture->settings;
    if (texture->noise.id != 0) {
        const std::filesystem::path noiseFile = request.pathOf ? request.pathOf(texture->noise.id)
                                                               : std::filesystem::path();
        if (noiseFile.empty()) {
            return loadError(std::format("the noise {:016x} is not in the project", texture->noise.id));
        }
        // И при ошибке: появится или исправится шум - текстура перечитается.
        result.dependencies.push_back(noiseFile);
        const auto shared = readJsonFile(noiseFile);
        auto sharedSettings = shared ? noiseFromJson(*shared, error) : std::nullopt;
        if (!sharedSettings) {
            result.error = "the noise '" + toGenericUtf8(noiseFile.filename()) + "' is not read"
                           + (error.empty() ? std::string() : ": " + error);

            return result;
        }
        settings = *sharedSettings;
    }
    result.resources.push_back(makeLoadedResource({}, buildNoiseTexture(*texture, Noise(settings))));

    return result;
}

} // namespace yqlora
