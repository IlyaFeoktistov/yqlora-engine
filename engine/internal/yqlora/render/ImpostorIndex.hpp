#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace yqlora {

class ResourceCache;
class ResourceDatabase;

// Импостер меша модели: ImpostorData из файла импостеров рядом с моделью
// (oak.glb.yimpostor у oak.glb), по ключу меша. Где лежит файл, помнится
// по мешу до смены файлов проекта (ResourceDatabase::filesRevision): поиск
// идёт каждый кадр для каждого дальнего меша, и строки путей там дороги.
class YQLORA_API ImpostorIndex {
public:
    // ID импостера меша mesh; 0 - его нет (меш не из модели, модель без
    // импостеров, файл ещё не прочитан).
    ResourceId find(ResourceCache& cache, ResourceId mesh);

private:
    struct Entry {
        // Файл импостеров модели меша; 0 - его нет.
        ResourceId set = 0;
        std::string meshKey;
    };

    const ResourceDatabase* m_database = nullptr;
    std::uint64_t m_filesRevision = 0;
    std::unordered_map<ResourceId, Entry> m_entries;
};

} // namespace yqlora
