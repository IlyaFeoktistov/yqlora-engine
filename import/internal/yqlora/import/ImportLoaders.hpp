#pragma once

#include "yqlora/import/ImportExport.hpp"

namespace yqlora {

class ResourceCache;

// Загрузчики исходников (glTF, картинки, шейдеры) вместо заглушек игры,
// которые читают только подготовленное.
YQLORA_IMPORT_API void addImportLoaders(ResourceCache& cache);

} // namespace yqlora
