#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <span>
#include <string_view>
#include <vector>

namespace yqlora {

// Шрифты .ttf и .otf: файл должен открываться FreeType.
class YQLORA_API FontLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

// Запасные шрифты из настроек импорта (.meta): ключ "fallbacks", список ID.
YQLORA_API std::vector<ResourceId> fontFallbacksFromJson(const nlohmann::json& import);

// Настройки импорта шрифта для .meta; пустой список не пишется.
YQLORA_API nlohmann::json fontImportToJson(std::span<const ResourceId> fallbacks);

} // namespace yqlora
