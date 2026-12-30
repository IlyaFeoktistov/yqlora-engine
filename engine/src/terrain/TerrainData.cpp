#include "yqlora/terrain/TerrainData.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <zstd.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <format>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstTerrainVersion = 1;
constexpr std::array<Migration, 0> kTerrainMigrations{};
constexpr FileFormat kTerrainFormat{"Terrain", kFirstTerrainVersion, kTerrainMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kTerrainFileExtension};
constexpr int kHeightBytes = sizeof(std::uint16_t);
constexpr int kByteMapBytes = sizeof(std::uint8_t);

bool sideInRange(int side, int lowest, int highest)
{
    return side >= lowest && side <= highest && std::has_single_bit(static_cast<unsigned>(side));
}

// Значения карты байтами; Byte с const у неизменяемых данных.
template <typename Byte, typename Values>
std::span<Byte> bytesOf(Values& values)
{
    return {reinterpret_cast<Byte*>(values.data()), values.size() * sizeof(values[0])};
}

template <typename Byte, typename Data>
std::vector<TerrainMap<Byte>> mapsOf(Data& data)
{
    const int samples = terrainSamples(data.settings);
    std::vector<TerrainMap<Byte>> maps;
    maps.push_back({bytesOf<Byte>(data.heights), samples, kHeightBytes});
    maps.push_back({bytesOf<Byte>(data.holes), samples, kByteMapBytes});
    for (auto& weights : data.weights) {
        maps.push_back({bytesOf<Byte>(weights), data.settings.weightResolution, kByteMapBytes});
    }
    for (auto& density : data.densities) {
        maps.push_back({bytesOf<Byte>(density), data.settings.detailResolution, kByteMapBytes});
    }

    return maps;
}

// Прямоугольник плитки в значениях карты.
struct TileRect {
    int x = 0;
    int z = 0;
    int width = 0;
    int depth = 0;
};

TileRect tileRect(int side, int tile)
{
    const int perSide = terrainTilesPerSide(side);
    const int x = tile % perSide * kTerrainTile;
    const int z = tile / perSide * kTerrainTile;

    return {x, z, std::min(kTerrainTile, side - x), std::min(kTerrainTile, side - z)};
}

} // namespace

float terrainHeight(const TerrainSettings& settings, std::uint16_t value)
{
    const float share = static_cast<float>(value) / static_cast<float>(kMaxTerrainHeightValue);

    return settings.minHeight + share * (settings.maxHeight - settings.minHeight);
}

std::uint16_t terrainHeightValue(const TerrainSettings& settings, float height)
{
    const float share = (height - settings.minHeight) / (settings.maxHeight - settings.minHeight);
    const float value = std::round(std::clamp(share, 0.0f, 1.0f) * static_cast<float>(kMaxTerrainHeightValue));

    return static_cast<std::uint16_t>(value);
}

bool validTerrainSettings(const TerrainSettings& settings, std::string& error)
{
    if (!std::isfinite(settings.size) || settings.size <= 0.0f) {
        error = std::format("the size {} is not a positive number", settings.size);

        return false;
    }
    if (!sideInRange(settings.resolution, kMinTerrainResolution, kMaxTerrainResolution)) {
        error = std::format(
            "the resolution {} is not a power of two from {} to {}",
            settings.resolution,
            kMinTerrainResolution,
            kMaxTerrainResolution
        );

        return false;
    }
    if (!sideInRange(settings.weightResolution, kMinTerrainWeightResolution, kMaxTerrainWeightResolution)) {
        error = std::format(
            "the weight resolution {} is not a power of two from {} to {}",
            settings.weightResolution,
            kMinTerrainWeightResolution,
            kMaxTerrainWeightResolution
        );

        return false;
    }
    if (!std::isfinite(settings.minHeight) || !std::isfinite(settings.maxHeight)
        || settings.maxHeight <= settings.minHeight) {
        error = std::format("the heights from {} to {} are not a range", settings.minHeight, settings.maxHeight);

        return false;
    }
    if (std::ssize(settings.layers) > kMaxTerrainLayers) {
        error = std::format("{} layers, at most {}", settings.layers.size(), kMaxTerrainLayers);

        return false;
    }
    if (!sideInRange(settings.detailResolution, kMinTerrainDetailResolution, kMaxTerrainDetailResolution)) {
        error = std::format(
            "the detail resolution {} is not a power of two from {} to {}",
            settings.detailResolution,
            kMinTerrainDetailResolution,
            kMaxTerrainDetailResolution
        );

        return false;
    }
    if (std::ssize(settings.details) > kMaxTerrainDetails) {
        error = std::format("{} detail kinds, at most {}", settings.details.size(), kMaxTerrainDetails);

        return false;
    }

    return true;
}

TerrainData makeTerrain(const TerrainSettings& settings, float height)
{
    const auto samples = static_cast<std::size_t>(terrainSamples(settings));
    const auto texels = static_cast<std::size_t>(settings.weightResolution);
    TerrainData data;
    data.settings = settings;
    data.heights.assign(samples * samples, terrainHeightValue(settings, height));
    data.holes.assign(samples * samples, 0);
    data.weights.assign(settings.layers.size(), std::vector<std::uint8_t>(texels * texels, 0));
    if (!data.weights.empty()) {
        std::ranges::fill(data.weights.front(), kFullTerrainWeight);
    }
    const auto detailTexels = static_cast<std::size_t>(settings.detailResolution);
    data.densities.assign(settings.details.size(), std::vector<std::uint8_t>(detailTexels * detailTexels, 0));

    return data;
}

std::vector<TerrainMap<std::uint8_t>> terrainMaps(TerrainData& data)
{
    return mapsOf<std::uint8_t>(data);
}

std::vector<TerrainMap<const std::uint8_t>> terrainMaps(const TerrainData& data)
{
    return mapsOf<const std::uint8_t>(data);
}

std::size_t terrainTileByteSize(int side, int valueBytes, int tile)
{
    const TileRect rect = tileRect(side, tile);

    return static_cast<std::size_t>(rect.width) * static_cast<std::size_t>(rect.depth)
           * static_cast<std::size_t>(valueBytes);
}

std::vector<std::uint8_t> terrainTileBytes(const TerrainMap<const std::uint8_t>& map, int tile)
{
    const TileRect rect = tileRect(map.side, tile);
    const auto rowBytes = static_cast<std::size_t>(rect.width * map.valueBytes);
    std::vector<std::uint8_t> bytes;
    bytes.reserve(rowBytes * static_cast<std::size_t>(rect.depth));
    for (int z = rect.z; z < rect.z + rect.depth; ++z) {
        const auto start = static_cast<std::size_t>((z * map.side + rect.x) * map.valueBytes);
        const auto row = map.bytes.subspan(start, rowBytes);
        bytes.insert(bytes.end(), row.begin(), row.end());
    }

    return bytes;
}

void setTerrainTileBytes(const TerrainMap<std::uint8_t>& map, int tile, std::span<const std::uint8_t> bytes)
{
    const TileRect rect = tileRect(map.side, tile);
    const auto rowBytes = static_cast<std::size_t>(rect.width * map.valueBytes);
    for (int row = 0; row < rect.depth; ++row) {
        const auto start = static_cast<std::size_t>(((rect.z + row) * map.side + rect.x) * map.valueBytes);
        std::ranges::copy(
            bytes.subspan(static_cast<std::size_t>(row) * rowBytes, rowBytes),
            map.bytes.begin() + static_cast<std::ptrdiff_t>(start)
        );
    }
}

Json terrainHeaderToJson(const TerrainSettings& settings)
{
    Json header = recordToJson(settings);
    kTerrainFormat.stamp(header);

    return header;
}

std::optional<TerrainData> terrainFromBytes(std::span<const std::uint8_t> bytes, std::string& error)
{
    ByteReader reader(bytes);
    std::string magic;
    for (std::size_t i = 0; i < kTerrainFileMagic.size(); ++i) {
        magic.push_back(reader.read<char>());
    }
    if (reader.failed() || magic != kTerrainFileMagic) {
        error = "not a terrain file";

        return std::nullopt;
    }
    Json header = reader.readJson();
    if (reader.failed() || !header.is_object()) {
        error = "the terrain header is not readable";

        return std::nullopt;
    }
    if (!kTerrainFormat.migrate(header)) {
        error = std::format(
            "the terrain format version {} is not supported, this engine reads up to {}",
            FileFormat::versionOf(header),
            kTerrainFormat.current()
        );

        return std::nullopt;
    }
    const auto settings = recordFromJson<TerrainSettings>(header);
    if (!settings) {
        error = "a field of the terrain header has a wrong value";

        return std::nullopt;
    }
    if (!validTerrainSettings(*settings, error)) {
        return std::nullopt;
    }
    TerrainData data = makeTerrain(*settings);
    std::vector<std::uint8_t> tile;
    for (const TerrainMap<std::uint8_t>& map : terrainMaps(data)) {
        for (int index = 0; index < terrainTileCount(map.side); ++index) {
            const std::vector<std::uint8_t> packed = reader.readArray<std::uint8_t>();
            const std::size_t size = terrainTileByteSize(map.side, map.valueBytes, index);
            // Размер из кадра zstd: испорченная плитка не просит лишней памяти.
            if (reader.failed() || ZSTD_getFrameContentSize(packed.data(), packed.size()) != size) {
                error = "a terrain tile is cut short or broken";

                return std::nullopt;
            }
            tile.resize(size);
            const std::size_t written = ZSTD_decompress(tile.data(), tile.size(), packed.data(), packed.size());
            if (ZSTD_isError(written) || written != size) {
                error = "a terrain tile does not unpack";

                return std::nullopt;
            }
            setTerrainTileBytes(map, index, tile);
        }
    }
    if (!reader.finished()) {
        error = "the terrain file has extra bytes at the end";

        return std::nullopt;
    }

    return data;
}

void terrainReferences(const void* data, const ReferenceContext&, std::vector<ResourceId>& out)
{
    const TerrainSettings& settings = static_cast<const TerrainData*>(data)->settings;
    for (const Ref<TerrainLayerData>& layer : settings.layers) {
        out.push_back(layer.id);
    }
    for (const TerrainDetail& detail : settings.details) {
        out.push_back(detail.mesh.id);
        out.push_back(detail.material.id);
    }
}

std::span<const std::string_view> TerrainLoader::extensions() const
{
    return kExtensions;
}

std::string_view TerrainLoader::kind() const
{
    return TerrainData::kResourceKind;
}

LoadResult TerrainLoader::load(const LoadRequest& request) const
{
    std::string error;
    auto data = terrainFromBytes(
        {reinterpret_cast<const std::uint8_t*>(request.bytes.data()), request.bytes.size()},
        error
    );
    if (!data) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*data)));

    return result;
}

} // namespace yqlora
