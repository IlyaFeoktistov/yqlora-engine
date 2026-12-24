#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <filesystem>
#include <string>
#include <vector>

namespace yqlora {

class Project;
class ResourceCache;
class TypeRegistry;

// Файлы проекта, которые нужны собранной игре, и то, чего не хватает.
struct PackageContents {
    // В порядке обхода, каждый один раз.
    std::vector<ResourceId> files;
    // Ресурсы, на которые ссылаются, но которых нет или которые не
    // загрузились, с тем, кто на них ссылается: с ними игра была бы сломана.
    std::vector<std::string> errors;
};

// Обход от ссылок в настройках проекта (стартовая сцена, глобальные узлы,
// сцены сборки) по ссылкам в данных ресурсов (ResourceReferences), плюс
// файлы папок BuildSettings::alwaysInclude. cache - кэш проекта с
// загрузчиками импорта, registry - типы игры вместе с модулем: по ним
// читаются свойства её компонентов.
YQLORA_IMPORT_API PackageContents
collectPackageFiles(ResourceCache& cache, const Project& project, const TypeRegistry& registry);

// Пакет игры output из файлов collectPackageFiles и настроек проекта.
// false с причинами в errors, если чего-то не хватает или пакет не
// записался; прежний пакет тогда остаётся.
YQLORA_IMPORT_API bool buildPackage(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    const std::filesystem::path& output,
    std::vector<std::string>& errors
);

} // namespace yqlora
