#include "yqlora/resource/ResourceSource.hpp"

#include "yqlora/platform/Files.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ImportCache.hpp"
#include "yqlora/resource/Package.hpp"

namespace yqlora {

namespace fs = std::filesystem;

FileStamp diskStampOf(const fs::path& file)
{
    FileStamp stamp;
    std::error_code ec;
    stamp.existed = fs::is_regular_file(file, ec);
    if (stamp.existed) {
        stamp.time = fs::last_write_time(file, ec);
    }

    return stamp;
}

ProjectFolderSource::ProjectFolderSource(fs::path directory, std::shared_ptr<ImportCache> importCache)
    : m_directory(std::move(directory))
    , m_importCache(std::move(importCache))
{
}

FileStamp ProjectFolderSource::stamp(const fs::path& file) const
{
    return diskStampOf(m_directory / file);
}

LoadResult ProjectFolderSource::load(const ResourceLoader& loader, LoadRequest request) const
{
    const auto bytes = platform::readFile(request.file);
    if (!bytes) {
        return loadError("the file cannot be read");
    }
    request.bytes = *bytes;

    return m_importCache->load(loader, request);
}

PackageSource::PackageSource(std::shared_ptr<const Package> package, const CookedFormats& formats)
    : m_package(std::move(package))
    , m_formats(formats)
{
    for (const PackageFile& file : m_package->index().files) {
        m_byPath[file.path.lexically_normal()] = &file;
    }
}

FileStamp PackageSource::stamp(const fs::path& file) const
{
    return {m_byPath.contains(file.lexically_normal()), {}};
}

LoadResult PackageSource::load(const ResourceLoader& loader, LoadRequest request) const
{
    const auto found = m_byPath.find(request.relative.lexically_normal());
    if (found == m_byPath.end()) {
        return loadError("the file is not in the game package");
    }
    const PackageFile& entry = *found->second;
    const auto bytes = m_package->read(entry);
    if (!bytes) {
        return loadError("the package entry of the file is damaged");
    }
    if (entry.storage == PackageStorage::Source) {
        request.bytes = std::string_view(reinterpret_cast<const char*>(bytes->bytes.data()), bytes->bytes.size());

        return loader.load(request);
    }
    ByteReader in(bytes->bytes);
    auto resources = readCookedResources(m_formats, in);
    if (!resources || !in.finished()) {
        return loadError("the package entry of the file is damaged or made by another version of the engine");
    }
    LoadResult result;
    result.resources = std::move(*resources);

    return result;
}

} // namespace yqlora
