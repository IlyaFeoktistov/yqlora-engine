#pragma once

#include "yqlora/core/Export.hpp"

namespace yqlora {

class ResourceCache;

// Загрузчики файлов, которые читает игра: JSON-ресурсы, шрифты и звуки, а модели,
// картинки и шейдеры - только подготовленными (CookedOnlyLoader). Разбор
// исходников добавляет библиотека импорта (addImportLoaders).
YQLORA_API void addEngineLoaders(ResourceCache& cache);

} // namespace yqlora
