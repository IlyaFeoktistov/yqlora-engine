#include "yqlora/foliage/FoliageFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/resource/ByteStream.hpp"

#include <array>
#include <format>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstFoliageVersion = 1;
constexpr std::array<Migration, 0> kFoliageMigrations{};
constexpr FileFormat kFoliageFormat{"Foliage", kFirstFoliageVersion, kFoliageMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kFoliageFileExtension};
constexpr const char* kKindsKey = "kinds";

} // namespace

std::vector<std::uint8_t> foliageFileBytes(const FoliageData& data)
{
    Json header = Json::object();
    Json kinds = Json::array();
    for (const FoliageKind& kind : data.kinds) {
        kinds.push_back(recordToJson(kind));
    }
    header[kKindsKey] = std::move(kinds);
    kFoliageFormat.stamp(header);
    ByteWriter writer;
    for (const char letter : kFoliageFileMagic) {
        writer.write(letter);
    }
    writer.writeJson(header);
    writer.writeArray(std::span<const FoliageInstance>(data.instances));

    return writer.take();
}

std::optional<FoliageData> foliageFromBytes(std::span<const std::uint8_t> bytes, std::string& error)
{
    ByteReader reader(bytes);
    std::string magic;
    for (std::size_t i = 0; i < kFoliageFileMagic.size(); ++i) {
        magic.push_back(reader.read<char>());
    }
    if (reader.failed() || magic != kFoliageFileMagic) {
        error = "not a foliage file";

        return std::nullopt;
    }
    Json header = reader.readJson();
    if (reader.failed() || !header.is_object()) {
        error = "the foliage header is not readable";

        return std::nullopt;
    }
    if (!kFoliageFormat.migrate(header)) {
        error = std::format(
            "the foliage format version {} is not supported, this engine reads up to {}",
            FileFormat::versionOf(header),
            kFoliageFormat.current()
        );

        return std::nullopt;
    }
    FoliageData data;
    const auto kinds = header.find(kKindsKey);
    if (kinds != header.end() && kinds->is_array()) {
        for (const Json& entry : *kinds) {
            const auto kind = recordFromJson<FoliageKind>(entry);
            if (!kind) {
                error = "a kind of the foliage header has a wrong value";

                return std::nullopt;
            }
            data.kinds.push_back(*kind);
        }
    }
    data.instances = reader.readArray<FoliageInstance>();
    if (!reader.finished()) {
        error = "the foliage instances are cut short or have extra bytes";

        return std::nullopt;
    }
    // Экземпляр вида, которого нет, рисовать нечем.
    std::erase_if(data.instances, [&](const FoliageInstance& instance) {
        return instance.kind >= data.kinds.size();
    });

    return data;
}

bool writeFoliageFile(const std::filesystem::path& file, const FoliageData& data)
{
    const std::vector<std::uint8_t> bytes = foliageFileBytes(data);

    return platform::writeFileAtomically(file, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
}

std::span<const std::string_view> FoliageLoader::extensions() const
{
    return kExtensions;
}

std::string_view FoliageLoader::kind() const
{
    return FoliageData::kResourceKind;
}

LoadResult FoliageLoader::load(const LoadRequest& request) const
{
    std::string error;
    auto data = foliageFromBytes(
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

void foliageReferences(const void* data, const ReferenceContext&, std::vector<ResourceId>& out)
{
    for (const FoliageKind& kind : static_cast<const FoliageData*>(data)->kinds) {
        out.push_back(kind.prefab.id);
    }
}

} // namespace yqlora
