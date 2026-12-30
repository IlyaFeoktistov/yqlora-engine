#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

inline constexpr std::string_view kNoiseTextureFileExtension = ".ynoisetex";

inline constexpr int kDefaultNoiseTextureSize = 512;
inline constexpr int kMaxNoiseTextureSize = 4096;
inline constexpr float kDefaultSeamlessBlend = 0.1f;
inline constexpr float kDefaultBumpStrength = 8.0f;

enum class NoiseTextureMap : std::uint8_t {
    // Серый: значение шума в RGB.
    Color,
    // Карта нормалей в касательном пространстве по высоте из шума, +Y вверх.
    NormalMap,
};

// Объёмная текстура придёт с 3D текстурами в RHI.
enum class NoiseTextureDimensions : std::uint8_t {
    Flat,
};

// Документ .ynoisetex: из какого шума и какая картинка.
struct NoiseTextureSettings {
    // Общий шум из .ynoise; пусто - свой шум settings. Оба сразу файл не
    // держит.
    Ref<NoiseAsset> noise{};
    NoiseSettings settings{};
    int width = kDefaultNoiseTextureSize;
    int height = kDefaultNoiseTextureSize;
    NoiseTextureDimensions dimensions = NoiseTextureDimensions::Flat;
    // Картинка повторяется без шва: её края смешаны с противоположными на
    // долю размера seamlessBlend (0..1).
    bool seamless = false;
    float seamlessBlend = kDefaultSeamlessBlend;
    bool invert = false;
    // Значения растянуты в [0, 1] по их настоящим минимуму и максимуму;
    // иначе [-1, 1] переводится в [0, 1].
    bool normalize = true;
    NoiseTextureMap mapType = NoiseTextureMap::Color;
    // Во сколько раз наклон высоты круче у карты нормалей.
    float bumpStrength = kDefaultBumpStrength;
    // У карты нормалей всегда Linear.
    ColorSpace colorSpace = ColorSpace::Linear;

    bool operator==(const NoiseTextureSettings&) const = default;
};

// Картинка из шума noise по настройкам texture: RGBA8, строки делятся между
// потоками; размер ограничен kMaxNoiseTextureSize.
YQLORA_API TextureData buildNoiseTexture(const NoiseTextureSettings& texture, const Noise& noise);

// Настройки из документа .ynoisetex (формат "NoiseTexture" версии 1);
// nullopt и текст в error, если документ не текстура шума, держит и noise,
// и settings, или поле не того типа.
YQLORA_API std::optional<NoiseTextureSettings> noiseTextureFromJson(const nlohmann::json& document, std::string& error);

// Свой шум settings пишется, только когда ссылки noise нет.
YQLORA_API nlohmann::json noiseTextureToJson(const NoiseTextureSettings& texture);

// Атомарно; поля, которых нет в записи, остаются в файле (updateJsonFile).
YQLORA_API bool writeNoiseTextureFile(const std::filesystem::path& file, const NoiseTextureSettings& texture);

// Текстура из .ynoisetex. Общий шум читает файлом через LoadRequest::pathOf
// и пишет его в зависимости: изменённый шум перестраивает текстуру, а в
// пакет игры идёт готовая картинка.
class YQLORA_API NoiseTextureLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;

    bool threadSafe() const override
    {
        return false;
    }
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::NoiseTextureMap, "Color", "NormalMap")
YQLORA_ENUM_NAMES(yqlora::NoiseTextureDimensions, "2D")

YQLORA_RECORD(
    yqlora::NoiseTextureSettings,
    field("noise", &yqlora::NoiseTextureSettings::noise),
    field("settings", &yqlora::NoiseTextureSettings::settings),
    field("width", &yqlora::NoiseTextureSettings::width).range(1.0f, static_cast<float>(yqlora::kMaxNoiseTextureSize)),
    field("height", &yqlora::NoiseTextureSettings::height)
        .range(1.0f, static_cast<float>(yqlora::kMaxNoiseTextureSize)),
    field("dimensions", &yqlora::NoiseTextureSettings::dimensions),
    field("seamless", &yqlora::NoiseTextureSettings::seamless),
    field("seamlessBlend", &yqlora::NoiseTextureSettings::seamlessBlend).range(0.0f, 1.0f),
    field("invert", &yqlora::NoiseTextureSettings::invert),
    field("normalize", &yqlora::NoiseTextureSettings::normalize),
    field("mapType", &yqlora::NoiseTextureSettings::mapType),
    field("bumpStrength", &yqlora::NoiseTextureSettings::bumpStrength).min(0.0f).shownWhen("mapType", {"NormalMap"}),
    field("colorSpace", &yqlora::NoiseTextureSettings::colorSpace).shownWhen("mapType", {"Color"})
)
