#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/i18n/Translation.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace yqlora {

// Перевод из документа .ytr (формат "Translation" версии 1):
// {"language": "ru", "texts": {"menu.play": "Играть"}}. Тексты в файле - по
// ключу, как их пишет переводчик; nullopt и текст в error, если документ не
// перевод или значение не строка.
YQLORA_API std::optional<TranslationData> translationFromJson(const nlohmann::json& document, std::string& error);

// Ключи по алфавиту, у повторённого ключа - последний текст.
YQLORA_API nlohmann::json translationToJson(const TranslationData& translation);

// Атомарно (platform::writeFileAtomically).
YQLORA_API bool writeTranslationFile(const std::filesystem::path& file, const TranslationData& translation);

class YQLORA_API TranslationLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
