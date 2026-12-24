#include "yqlora/import/PackageEntry.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <format>

namespace yqlora {

std::optional<PackageEntry> packageEntryOf(
    ResourceCache& cache,
    const Project& project,
    ResourceId file,
    std::string& error
)
{
    const ResourceDatabase& database = project.resources();
    const auto path = database.path(file);
    if (!path || database.fileOf(file) != file) {
        error = std::format("resource {:016x} is not a file of the project", file);

        return std::nullopt;
    }
    const std::string name = toGenericUtf8(*path);
    std::vector<LoadedResource> resources;
    for (const ResourceId id : cache.resourcesOf(file)) {
        // Вложенного ресурса уже нет в файле: в пакет он не идёт.
        auto [kind, data] = cache.shareAny(id);
        if (data) {
            resources.push_back({std::string(database.key(id)), kind, std::const_pointer_cast<void>(data)});
        }
    }
    const ResourceStatus* status = cache.status(file);
    if (!status || status->state != ResourceState::Ready) {
        error = "'" + name + "' is not loaded" + (status ? ": " + status->message : std::string());

        return std::nullopt;
    }

    PackageEntry entry;
    entry.file.path = *path;
    entry.file.meta = {file, database.subresources(file), database.importSettings(file)};
    ByteWriter cooked;
    if (writeCookedResources(cache.cookedFormats(), resources, cooked)) {
        entry.file.storage = PackageStorage::Cooked;
        entry.bytes = cooked.take();

        return entry;
    }
    const auto source = platform::readFile(project.directory() / *path);
    if (!source) {
        error = "'" + name + "' cannot be read";

        return std::nullopt;
    }
    entry.file.storage = PackageStorage::Source;
    entry.bytes.assign(source->begin(), source->end());

    return entry;
}

} // namespace yqlora
