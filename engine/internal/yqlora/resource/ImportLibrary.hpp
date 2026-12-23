#pragma once

namespace yqlora {

class ResourceCache;

// Библиотека импорта (yqlora_import), которую проигрыватель подгружает во
// время работы, чтобы запускать проект из исходников: входная функция,
// которая добавляет загрузчики исходников в кэш ресурсов. Имя файла
// библиотеки сборка передаёт движку (YQLORA_IMPORT_LIBRARY_FILE).
inline constexpr char kImportEntryName[] = "yqloraAddImportLoaders";
using ImportEntry = void (*)(ResourceCache& cache);

} // namespace yqlora
