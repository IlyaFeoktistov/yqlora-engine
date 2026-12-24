#include "yqlora/resource/Package.hpp"

#include "yqlora/core/Utf8Path.hpp"

#include <zstd.h>

#include <algorithm>

namespace yqlora {

namespace {

// Запись [offset, offset + size) целиком внутри пакета из total байт.
bool fits(std::uint64_t offset, std::uint64_t size, std::size_t total)
{
    return offset <= total && size <= total - offset;
}

} // namespace

void writePackageHeader(const PackageHeader& header, ByteWriter& out)
{
    out.write(header.magic);
    out.write(header.version);
    out.write(header.indexOffset);
    out.write(header.indexPackedSize);
    out.write(header.indexSize);
}

std::optional<PackageHeader> readPackageHeader(ByteReader& in)
{
    PackageHeader header;
    header.magic = in.read<std::uint32_t>();
    header.version = in.read<std::uint32_t>();
    header.indexOffset = in.read<std::uint64_t>();
    header.indexPackedSize = in.read<std::uint64_t>();
    header.indexSize = in.read<std::uint64_t>();
    if (in.failed() || header.magic != PackageHeader::kMagic) {
        return std::nullopt;
    }

    return header;
}

void writePackageIndex(const PackageIndex& index, ByteWriter& out)
{
    out.writeString(index.projectName);
    out.writeSize(index.settings.size());
    for (const auto& [name, values] : index.settings) {
        out.writeString(name);
        out.writeString(values);
    }
    out.writeSize(index.files.size());
    for (const PackageFile& file : index.files) {
        out.writeString(toGenericUtf8(file.path));
        out.write(file.meta.id);
        out.writeSize(file.meta.subresources.size());
        for (const auto& [key, id] : file.meta.subresources) {
            out.writeString(key);
            out.write(id);
        }
        out.writeString(file.meta.import);
        out.write(file.storage);
        out.write(file.offset);
        out.write(file.packedSize);
        out.write(file.size);
    }
}

std::optional<PackageIndex> readPackageIndex(ByteReader& in)
{
    PackageIndex index;
    index.projectName = in.readString();
    const std::size_t sections = in.readSize();
    for (std::size_t i = 0; i < sections && !in.failed(); ++i) {
        std::string name = in.readString();
        index.settings[std::move(name)] = in.readString();
    }
    const std::size_t files = in.readSize();
    for (std::size_t i = 0; i < files && !in.failed(); ++i) {
        PackageFile file;
        file.path = fromUtf8(in.readString());
        file.meta.id = in.read<ResourceId>();
        const std::size_t nested = in.readSize();
        for (std::size_t j = 0; j < nested && !in.failed(); ++j) {
            std::string key = in.readString();
            file.meta.subresources[std::move(key)] = in.read<ResourceId>();
        }
        file.meta.import = in.readString();
        file.storage = in.read<PackageStorage>();
        file.offset = in.read<std::uint64_t>();
        file.packedSize = in.read<std::uint64_t>();
        file.size = in.read<std::uint64_t>();
        if (file.storage != PackageStorage::Cooked && file.storage != PackageStorage::Source) {
            in.fail();
        }
        index.files.push_back(std::move(file));
    }
    if (!in.finished()) {
        return std::nullopt;
    }

    return index;
}

std::optional<std::vector<std::uint8_t>> unpackBytes(std::span<const std::uint8_t> packed, std::size_t size)
{
    // Размер из кадра zstd: испорченное оглавление не просит гигабайты.
    if (ZSTD_getFrameContentSize(packed.data(), packed.size()) != size) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(size);
    const std::size_t written = ZSTD_decompress(bytes.data(), bytes.size(), packed.data(), packed.size());
    if (ZSTD_isError(written) || written != size) {
        return std::nullopt;
    }

    return bytes;
}

Package::Package(const std::filesystem::path& file)
    : m_file(file)
    , m_mapped(file)
{
}

std::unique_ptr<Package> Package::open(const std::filesystem::path& file, std::string& error)
{
    std::unique_ptr<Package> package(new Package(file));
    if (!package->m_mapped.opened()) {
        error = package->m_mapped.error();

        return nullptr;
    }
    const std::span<const std::uint8_t> bytes = package->m_mapped.bytes();
    ByteReader headerIn(bytes);
    const auto header = readPackageHeader(headerIn);
    if (!header) {
        error = "not a game package";

        return nullptr;
    }
    if (header->version != PackageHeader::kVersion) {
        error = "the package is made by another version of the engine";

        return nullptr;
    }
    std::optional<PackageIndex> index;
    if (fits(header->indexOffset, header->indexPackedSize, bytes.size())) {
        const auto packed = bytes.subspan(header->indexOffset, header->indexPackedSize);
        if (const auto unpacked = unpackBytes(packed, header->indexSize)) {
            ByteReader in(*unpacked);
            index = readPackageIndex(in);
        }
    }
    const bool entriesFit = index && std::ranges::all_of(index->files, [&](const PackageFile& entry) {
                                return fits(entry.offset, entry.packedSize, bytes.size())
                                       && entry.packedSize <= entry.size;
                            });
    if (!entriesFit) {
        error = "the package index is damaged";

        return nullptr;
    }
    package->m_index = std::move(*index);
    for (std::size_t i = 0; i < package->m_index.files.size(); ++i) {
        package->m_byId[package->m_index.files[i].meta.id] = i;
    }

    return package;
}

const PackageFile* Package::find(ResourceId id) const
{
    const auto it = m_byId.find(id);

    return it != m_byId.end() ? &m_index.files[it->second] : nullptr;
}

std::optional<PackageBytes> Package::read(const PackageFile& file) const
{
    const auto stored = m_mapped.bytes().subspan(file.offset, file.packedSize);
    if (file.packedSize == file.size) {
        return PackageBytes{{}, stored};
    }
    auto unpacked = unpackBytes(stored, file.size);
    if (!unpacked) {
        return std::nullopt;
    }
    PackageBytes result{std::move(*unpacked), {}};
    result.bytes = result.unpacked;

    return result;
}

} // namespace yqlora
