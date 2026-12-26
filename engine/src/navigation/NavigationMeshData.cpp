#include "yqlora/navigation/NavigationMeshData.hpp"

#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/ByteStream.hpp"

#include <array>
#include <format>

namespace yqlora {

namespace {

constexpr std::string_view kMagic = "YQNAVMSH";
constexpr std::uint32_t kFormatVersion = 1;
constexpr std::array<std::string_view, 1> kExtensions{kNavigationMeshFileExtension};

} // namespace

std::vector<std::uint8_t> navigationMeshFileBytes(const NavigationMeshData& data)
{
    ByteWriter writer;
    for (const char c : kMagic) {
        writer.write(c);
    }
    writer.write(kFormatVersion);
    writer.write(data.origin);
    writer.write(data.cellSize);
    writer.write(data.cellHeight);
    writer.write(static_cast<std::int32_t>(data.tileCells));
    writer.write(data.agentRadius);
    writer.write(data.agentHeight);
    writer.write(data.stepHeight);
    writer.write(static_cast<std::int32_t>(data.maxTiles));
    writer.write(static_cast<std::int32_t>(data.maxPolygons));
    writer.writeSize(data.layers.size());
    for (const NavigationLayerData& layer : data.layers) {
        writer.write(static_cast<std::int32_t>(layer.x));
        writer.write(static_cast<std::int32_t>(layer.y));
        writer.write(static_cast<std::int32_t>(layer.layer));
        writer.writeArray(std::span<const std::uint8_t>(layer.bytes));
    }
    writer.writeSize(data.links.size());
    for (const NavigationLinkData& link : data.links) {
        writer.write(link.start);
        writer.write(link.end);
        writer.write(link.radius);
        writer.write(link.area);
        writer.write(link.kind);
        writer.write(static_cast<std::uint8_t>(link.bidirectional));
        writer.write(link.speed);
        writer.write(link.jumpHeight);
    }

    return writer.take();
}

std::optional<NavigationMeshData> navigationMeshFromBytes(std::string_view bytes, std::string& error)
{
    ByteReader reader({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
    std::string magic;
    for (std::size_t i = 0; i < kMagic.size(); ++i) {
        magic.push_back(reader.read<char>());
    }
    if (reader.failed() || magic != kMagic) {
        error = "not a file of a navigation map";

        return std::nullopt;
    }
    const auto version = reader.read<std::uint32_t>();
    if (version == 0 || version > kFormatVersion) {
        error = std::format("format version {} is not supported, this engine reads up to {}", version, kFormatVersion);

        return std::nullopt;
    }
    NavigationMeshData data;
    data.origin = reader.read<Vec3>();
    data.cellSize = reader.read<float>();
    data.cellHeight = reader.read<float>();
    data.tileCells = reader.read<std::int32_t>();
    data.agentRadius = reader.read<float>();
    data.agentHeight = reader.read<float>();
    data.stepHeight = reader.read<float>();
    data.maxTiles = reader.read<std::int32_t>();
    data.maxPolygons = reader.read<std::int32_t>();
    // Слой не короче своих номеров и длины: так счёт не уйдёт за буфер.
    const std::size_t count = reader.readSize(3 * sizeof(std::int32_t) + sizeof(std::uint64_t));
    data.layers.reserve(count);
    for (std::size_t i = 0; i < count && !reader.failed(); ++i) {
        NavigationLayerData layer;
        layer.x = reader.read<std::int32_t>();
        layer.y = reader.read<std::int32_t>();
        layer.layer = reader.read<std::int32_t>();
        layer.bytes = reader.readArray<std::uint8_t>();
        data.layers.push_back(std::move(layer));
    }
    // Связь не короче концов: так счёт не уйдёт за буфер.
    const std::size_t links = reader.readSize(sizeof(Vec3) * 2);
    for (std::size_t i = 0; i < links && !reader.failed(); ++i) {
        NavigationLinkData link;
        link.start = reader.read<Vec3>();
        link.end = reader.read<Vec3>();
        link.radius = reader.read<float>();
        link.area = reader.read<std::uint8_t>();
        link.kind = reader.read<NavigationLinkKind>();
        link.bidirectional = reader.read<std::uint8_t>() != 0;
        link.speed = reader.read<float>();
        link.jumpHeight = reader.read<float>();
        data.links.push_back(link);
    }
    if (!reader.finished()) {
        error = "the navigation map is cut short or broken";

        return std::nullopt;
    }

    return data;
}

bool writeNavigationMeshFile(const std::filesystem::path& file, const NavigationMeshData& data)
{
    const std::vector<std::uint8_t> bytes = navigationMeshFileBytes(data);

    return platform::writeFileAtomically(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

std::span<const std::string_view> NavigationMeshLoader::extensions() const
{
    return kExtensions;
}

std::string_view NavigationMeshLoader::kind() const
{
    return NavigationMeshData::kResourceKind;
}

LoadResult NavigationMeshLoader::load(const LoadRequest& request) const
{
    std::string error;
    auto data = navigationMeshFromBytes(request.bytes, error);
    if (!data) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*data)));

    return result;
}

} // namespace yqlora
