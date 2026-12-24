#pragma once

#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

inline constexpr std::string_view kTranslationFileExtension = ".ytr";

// Текст игры по ключу на языке перевода.
struct TranslationEntry {
    std::string key;
    std::string text;

    bool operator==(const TranslationEntry&) const = default;
};

// Перевод текстов игры на один язык (.ytr): ключи, по которым игра
// показывает текст (надписи с translate, Script::tr), и тексты на языке
// language. Переводы игры перечислены в General > Translations.
struct TranslationData {
    static constexpr std::string_view kResourceKind = kinds::kTranslation;

    // Код языка: "en", "ru", "de".
    std::string language;
    std::vector<TranslationEntry> texts;

    bool operator==(const TranslationData&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::TranslationEntry,
    field("key", &yqlora::TranslationEntry::key),
    field("text", &yqlora::TranslationEntry::text)
)

YQLORA_RECORD(
    yqlora::TranslationData,
    field("language", &yqlora::TranslationData::language),
    field("texts", &yqlora::TranslationData::texts)
)
