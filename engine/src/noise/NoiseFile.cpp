#include "yqlora/noise/NoiseFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/reflection/PropertyJson.hpp"

#include <array>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstNoiseVersion = 1;
constexpr std::array<Migration, 0> kNoiseMigrations{};
constexpr FileFormat kNoiseFormat{"Noise", kFirstNoiseVersion, kNoiseMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kNoiseFileExtension};

} // namespace

std::optional<NoiseSettings> noiseFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kNoiseFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    auto settings = recordFromJson<NoiseSettings>(migrated);
    if (!settings) {
        error = "a field has a wrong value";

        return std::nullopt;
    }

    return settings;
}

Json noiseToJson(const NoiseSettings& settings)
{
    Json document = recordToJson(settings);
    kNoiseFormat.stamp(document);

    return document;
}

bool writeNoiseFile(const std::filesystem::path& file, const NoiseSettings& settings)
{
    return updateJsonFile(file, noiseToJson(settings));
}

std::span<const std::string_view> NoiseLoader::extensions() const
{
    return kExtensions;
}

std::string_view NoiseLoader::kind() const
{
    return NoiseData::kResourceKind;
}

LoadResult NoiseLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto settings = noiseFromJson(*json, error);
    if (!settings) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, NoiseData{*settings}));

    return result;
}

} // namespace yqlora
