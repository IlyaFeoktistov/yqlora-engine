#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <span>
#include <stop_token>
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

// Ход сборки пакета из другого потока: остановка и доля сделанного.
struct PackageBuildControl {
    // Остановленная сборка не дописывает пакет, прежний остаётся.
    std::stop_token stop{};
    // Сколько файлов из total записано; зовётся из потока сборки.
    std::function<void(std::size_t written, std::size_t total)> progress{};
};

// Обход от ссылок в настройках проекта (стартовая сцена, глобальные узлы,
// сцены сборки) по ссылкам в данных ресурсов (ResourceReferences), плюс
// файлы папок BuildSettings::alwaysInclude. cache - кэш проекта с
// загрузчиками импорта, registry - типы игры вместе с модулем: по ним
// читаются свойства её компонентов.
YQLORA_IMPORT_API PackageContents collectPackageFiles(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    std::stop_token stop = {}
);

// Файлы, до которых можно дойти по ссылкам от ресурсов roots, с ними самими:
// так экспорт сцены находит всё, что ей нужно. Обход - как у collectPackageFiles.
YQLORA_IMPORT_API PackageContents collectReachableFiles(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    std::span<const ResourceId> roots
);

// Пакет игры output из файлов collectPackageFiles и настроек проекта.
// false с причинами в errors, если чего-то не хватает, пакет не
// записался или сборку остановили; прежний пакет тогда остаётся.
YQLORA_IMPORT_API bool buildPackage(
    ResourceCache& cache,
    const Project& project,
    const TypeRegistry& registry,
    const std::filesystem::path& output,
    std::vector<std::string>& errors,
    const PackageBuildControl& control = {}
);

} // namespace yqlora
