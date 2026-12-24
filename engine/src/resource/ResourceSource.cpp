#include "yqlora/resource/ResourceSource.hpp"

#include "yqlora/platform/Files.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ImportCache.hpp"
#include "yqlora/resource/Package.hpp"

#include <cassert>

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

ProjectFolderSource::ProjectFolderSource(const Project& project, ImportCache& importCache)
    : m_project(project)
    , m_importCache(importCache)
{
}

FileStamp ProjectFolderSource::stamp(const fs::path& file) const
{
    return diskStampOf(m_project.directory() / file);
}

LoadResult ProjectFolderSource::load(const ResourceLoader& loader, LoadRequest request)
{
    const auto bytes = platform::readFile(request.file);
    if (!bytes) {
        return loadError("the file cannot be read");
    }
    request.bytes = *bytes;

    return m_importCache.load(loader, request);
}

PackageSource::PackageSource(const Project& project, const CookedFormats& formats)
    : m_project(project)
    , m_formats(formats)
{
    assert(project.package() && "PackageSource: the project is not from a package");
}

FileStamp PackageSource::stamp(const fs::path& file) const
{
    return {m_project.package()->find(m_project.resources().id(file)) != nullptr, {}};
}

LoadResult PackageSource::load(const ResourceLoader& loader, LoadRequest request)
{
    const Package& package = *m_project.package();
    const PackageFile* entry = package.find(m_project.resources().id(request.relative));
    if (!entry) {
        return loadError("the file is not in the game package");
    }
    const auto bytes = package.read(*entry);
    if (!bytes) {
        return loadError("the package entry of the file is damaged");
    }
    if (entry->storage == PackageStorage::Source) {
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
