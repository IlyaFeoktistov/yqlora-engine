#include "yqlora/ui/ThemeFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/reflection/PropertyJson.hpp"

#include <array>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstThemeVersion = 1;
constexpr std::array<Migration, 0> kThemeMigrations{};
constexpr FileFormat kThemeFormat{"Theme", kFirstThemeVersion, kThemeMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kThemeFileExtension};

} // namespace

std::optional<ThemeData> themeFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kThemeFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    auto theme = recordFromJson<ThemeData>(migrated);
    if (!theme) {
        error = "a field has a wrong value";
    }

    return theme;
}

Json themeToJson(const ThemeData& theme)
{
    Json document = recordToJson(theme);
    kThemeFormat.stamp(document);

    return document;
}

bool writeThemeFile(const std::filesystem::path& file, const ThemeData& theme)
{
    return writeJsonFile(file, themeToJson(theme));
}

std::span<const std::string_view> ThemeLoader::extensions() const
{
    return kExtensions;
}

std::string_view ThemeLoader::kind() const
{
    return ThemeData::kResourceKind;
}

LoadResult ThemeLoader::load(const LoadRequest& request) const
{
    const auto json = readJsonFile(request.file);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto theme = themeFromJson(*json, error);
    if (!theme) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*theme)));

    return result;
}

} // namespace yqlora
