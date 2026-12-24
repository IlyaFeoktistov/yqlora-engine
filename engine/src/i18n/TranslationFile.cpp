#include "yqlora/i18n/TranslationFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"

#include <array>
#include <map>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstTranslationVersion = 1;
constexpr std::array<Migration, 0> kTranslationMigrations{};
constexpr FileFormat kTranslationFormat{"Translation", kFirstTranslationVersion, kTranslationMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kTranslationFileExtension};
constexpr const char* kLanguageKey = "language";
constexpr const char* kTextsKey = "texts";

} // namespace

std::optional<TranslationData> translationFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kTranslationFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    TranslationData translation;
    const auto language = migrated.find(kLanguageKey);
    if (language == migrated.end() || !language->is_string()) {
        error = "no language code";

        return std::nullopt;
    }
    translation.language = language->get<std::string>();
    const auto texts = migrated.find(kTextsKey);
    if (texts != migrated.end()) {
        if (!texts->is_object()) {
            error = "texts are not an object of key and text";

            return std::nullopt;
        }
        for (const auto& [key, text] : texts->items()) {
            if (!text.is_string()) {
                error = "the text of '" + key + "' is not a string";

                return std::nullopt;
            }
            translation.texts.push_back({.key = key, .text = text.get<std::string>()});
        }
    }

    return translation;
}

Json translationToJson(const TranslationData& translation)
{
    std::map<std::string, std::string> texts;
    for (const TranslationEntry& entry : translation.texts) {
        texts[entry.key] = entry.text;
    }
    Json document = Json::object();
    document[kLanguageKey] = translation.language;
    document[kTextsKey] = texts;
    kTranslationFormat.stamp(document);

    return document;
}

bool writeTranslationFile(const std::filesystem::path& file, const TranslationData& translation)
{
    return writeJsonFile(file, translationToJson(translation));
}

std::span<const std::string_view> TranslationLoader::extensions() const
{
    return kExtensions;
}

std::string_view TranslationLoader::kind() const
{
    return TranslationData::kResourceKind;
}

LoadResult TranslationLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto translation = translationFromJson(*json, error);
    if (!translation) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*translation)));

    return result;
}

} // namespace yqlora
