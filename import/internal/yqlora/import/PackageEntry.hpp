#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/resource/Package.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace yqlora {

class Project;
class ResourceCache;

// Файл проекта для записи в пакет: его место в оглавлении (без смещения) и байты.
struct PackageEntry {
    PackageFile file;
    std::vector<std::uint8_t> bytes;
};

// Файл file проекта project для пакета. Если у всех его ресурсов есть
// двоичная форма - ресурсы, как их загрузил cache (кэш с загрузчиками
// импорта: исходники разбираются один раз в кэше импорта), иначе сам файл.
// nullopt с причиной в error, если файла нет в проекте или он не
// загрузился: собранная игра без него была бы сломана.
YQLORA_IMPORT_API std::optional<PackageEntry> packageEntryOf(
    ResourceCache& cache,
    const Project& project,
    ResourceId file,
    std::string& error
);

} // namespace yqlora
