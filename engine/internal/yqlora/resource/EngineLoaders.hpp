#pragma once

namespace yqlora {

class ResourceCache;

// Загрузчики файлов, которые читает игра: JSON-ресурсы и шрифты, а модели,
// картинки и шейдеры - только подготовленными (CookedOnlyLoader). Разбор
// исходников добавляет библиотека импорта (addImportLoaders).
void addEngineLoaders(ResourceCache& cache);

} // namespace yqlora
