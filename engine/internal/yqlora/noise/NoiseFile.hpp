#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace yqlora {

inline constexpr std::string_view kNoiseFileExtension = ".ynoise";

// Ресурс шума: настройки, общие для скриптов и текстур шума.
struct NoiseData {
    static constexpr std::string_view kResourceKind = kinds::kNoise;

    NoiseSettings settings;
};

// Настройки из документа .ynoise (формат "Noise" версии 1): поля записи
// NoiseSettings, недостающие - по умолчанию, лишние пропускаются.
// nullopt и текст в error, если документ не шум, его версия не читается или
// поле не того типа.
YQLORA_API std::optional<NoiseSettings> noiseFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json noiseToJson(const NoiseSettings& settings);

// Атомарно; поля, которых нет в записи, остаются в файле (updateJsonFile).
YQLORA_API bool writeNoiseFile(const std::filesystem::path& file, const NoiseSettings& settings);

class YQLORA_API NoiseLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
