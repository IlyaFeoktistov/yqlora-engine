#pragma once

#include "yqlora/resource/ResourceId.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {
class ResourceCache;
class ResourceDatabase;
} // namespace yqlora

namespace yqlora::editor {

// Что можно выбрать в поле ссылки на ресурс (окно выбора).
struct ResourceChoice {
    ResourceId id = 0;
    // Имя в списке: имя встроенного ресурса, путь файла или имя вложенного.
    std::string label;
    // Файл, в котором лежит вложенный ресурс; пусто у встроенных и у файлов.
    std::string group;
    // Встроенный ресурс движка (cube, Standard), а не файл проекта.
    bool builtin = false;
};

// Вложенные ресурсы файла file (путь path), которые в нём сейчас есть, в
// порядке файла. Файл читается, только если в таких файлах бывают вложенные
// ресурсы (ResourceCache::nestedKindsOf).
std::vector<ResourceId> nestedResources(ResourceId file, const std::filesystem::path& path, ResourceCache& cache);

// Всё, что подходит полю ссылки на ресурсы вида kind (T::kResourceKind) с
// назначением use (uses::kSkyMaterial, пусто - любое): встроенные ресурсы,
// затем ресурсы проекта по путям, вложенные - под своим файлом. Файлы с
// вложенными ресурсами этого вида загружаются: так видно, какие из них ещё
// есть в файле; при назначении загружается и каждый ресурс вида, чтобы
// проверить его (fitsResourceUse). resources - nullptr без проекта.
std::vector<ResourceChoice> resourceChoices(
    std::string_view kind,
    std::string_view use,
    const ResourceDatabase* resources,
    ResourceCache& cache
);

// Что положить в поле вида kind с назначением use, если на него отпустили
// ресурс id: сам ресурс, если он подходит, а файл с вложенными ресурсами
// этого вида - первый подходящий из них (модель на поле меша - её первый
// меш). nullopt - ресурс не подходит.
std::optional<ResourceId> resourceForField(
    std::string_view kind,
    std::string_view use,
    ResourceId id,
    const ResourceDatabase* resources,
    ResourceCache& cache
);

// Папки проекта, в которых лежат его ресурсы, и все папки над ними: пути от
// папки проекта, по алфавиту. Для полей с папкой проекта (PropertyHint::ProjectFolder).
std::vector<std::string> resourceFolders(const ResourceDatabase& resources);

} // namespace yqlora::editor
