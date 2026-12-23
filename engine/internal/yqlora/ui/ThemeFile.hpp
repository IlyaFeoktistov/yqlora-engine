#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/ui/Theme.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace yqlora {

// Тема из документа .ytheme (формат "Theme" версии 1): поля записи
// ThemeData. nullopt и текст в error, если документ не тема, его версия не
// читается или поле не того типа.
YQLORA_API std::optional<ThemeData> themeFromJson(const nlohmann::json& document, std::string& error);

YQLORA_API nlohmann::json themeToJson(const ThemeData& theme);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeThemeFile(const std::filesystem::path& file, const ThemeData& theme);

// Темы проекта (.ytheme) в ThemeData.
class YQLORA_API ThemeLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
