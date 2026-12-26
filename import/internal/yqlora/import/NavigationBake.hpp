#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"

#include <optional>
#include <string>

namespace yqlora {

class NavigationRegion3D;
class Scene;

// Запекает карту навигации области: неподвижные коллайдеры её ветки на слоях
// region.layers (как их видит физика сцены) - в тайлы Detour для агента
// размеров области. nullopt - в ветке нет ни одной поверхности, по которой
// можно ходить, или нет физики (причина в error).
YQLORA_IMPORT_API std::optional<NavigationMeshData> bakeNavigation(
    Scene& scene,
    const NavigationRegion3D& region,
    std::string& error
);

} // namespace yqlora
