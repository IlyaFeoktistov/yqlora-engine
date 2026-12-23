#pragma once

#include "yqlora/import/ImportExport.hpp"

// YQLORA_IMPORT_API помечает то, что видно снаружи библиотеки импорта
// (yqlora_import): редактору, проигрывателю и программе подготовки шейдеров.
// Как YQLORA_IMPORT_API у библиотеки движка.
#if defined(_WIN32)
#if defined(YQLORA_BUILDING_IMPORT)
#define YQLORA_IMPORT_API __declspec(dllexport)
#else
#define YQLORA_IMPORT_API __declspec(dllimport)
#endif
#else
#define YQLORA_IMPORT_API __attribute__((visibility("default")))
#endif
