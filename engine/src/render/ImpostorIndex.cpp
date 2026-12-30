#include "yqlora/render/ImpostorIndex.hpp"

#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"

namespace yqlora {

ResourceId ImpostorIndex::find(ResourceCache& cache, ResourceId mesh)
{
    const ResourceDatabase* database = cache.database();
    if (!database) {
        return 0;
    }
    if (database != m_database || database->filesRevision() != m_filesRevision) {
        m_entries.clear();
        m_database = database;
        m_filesRevision = database->filesRevision();
    }
    auto [found, added] = m_entries.try_emplace(mesh);
    Entry& entry = found->second;
    if (added) {
        const ResourceId model = database->fileOf(mesh);
        const auto path = model != mesh ? database->path(model) : std::nullopt;
        if (path) {
            entry.set = database->id(fromUtf8(toGenericUtf8(*path) + std::string(kImpostorFileExtension)));
            entry.meshKey = std::string(database->key(mesh));
        }
    }
    if (entry.set == 0) {
        return 0;
    }
    const LoadedData<ImpostorSetData> set = cache.get<ImpostorSetData>(entry.set);
    if (!set) {
        return 0;
    }
    const auto impostor = set.data->meshes.find(entry.meshKey);

    return impostor != set.data->meshes.end() ? impostor->second : 0;
}

} // namespace yqlora
