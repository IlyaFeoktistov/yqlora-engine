#include "yqlora/terrain/TerrainLayerFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <algorithm>
#include <array>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstTerrainLayerVersion = 1;
constexpr std::array<Migration, 0> kTerrainLayerMigrations{};
constexpr FileFormat kTerrainLayerFormat{"TerrainLayer", kFirstTerrainLayerVersion, kTerrainLayerMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kTerrainLayerFileExtension};

} // namespace

std::optional<TerrainLayerData> terrainLayerFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kTerrainLayerFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    auto layer = recordFromJson<TerrainLayerData>(migrated);
    if (!layer) {
        error = "a field has a wrong value";

        return std::nullopt;
    }
    layer->tiling = std::max(layer->tiling, kMinTerrainLayerTiling);

    return layer;
}

Json terrainLayerToJson(const TerrainLayerData& layer)
{
    Json document = recordToJson(layer);
    kTerrainLayerFormat.stamp(document);

    return document;
}

bool writeTerrainLayerFile(const std::filesystem::path& file, const TerrainLayerData& layer)
{
    return writeJsonFile(file, terrainLayerToJson(layer));
}

std::span<const std::string_view> TerrainLayerLoader::extensions() const
{
    return kExtensions;
}

std::string_view TerrainLayerLoader::kind() const
{
    return TerrainLayerData::kResourceKind;
}

void terrainLayerReferences(const void* data, const ReferenceContext&, std::vector<ResourceId>& out)
{
    const auto& layer = *static_cast<const TerrainLayerData*>(data);
    out.insert(out.end(), {layer.albedo.id, layer.normal.id, layer.mask.id, layer.physicsMaterial.id});
}

LoadResult TerrainLayerLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto layer = terrainLayerFromJson(*json, error);
    if (!layer) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*layer)));

    return result;
}

} // namespace yqlora
