#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/navigation/NavigationMeshData.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace yqlora {

class NavigationRegion3D;
class Scene;

// Что печётся: треугольники неподвижных коллайдеров области в мире (по три
// числа на вершину, по три номера на треугольник) и размеры агента, клетки и
// тайла. Собирается из сцены в её потоке, печётся в любом.
struct NavigationBakeInput {
    std::vector<float> vertices;
    std::vector<int> triangles;
    // Область каждого треугольника: номер в разделе Navigation, 0 - Walkable.
    std::vector<std::uint8_t> areas;
    // Связи NavigationLink3D ветки области в мире.
    std::vector<NavigationLinkData> links;
    float agentRadius = 0.0f;
    float agentHeight = 0.0f;
    float maxSlope = 0.0f;
    float stepHeight = 0.0f;
    float cellSize = 0.0f;
    float cellHeight = 0.0f;
    int tileCells = 0;
};

// Неподвижные коллайдеры ветки области на слоях region.layers, как их видит
// физика сцены, с областями их NavigationSurface. Без физики - пусто.
YQLORA_IMPORT_API NavigationBakeInput navigationBakeInput(Scene& scene, const NavigationRegion3D& region);

// Запекает тайлы Detour. cancel - остановить (nullopt без ошибки), progress -
// доля готовых тайлов. nullopt - нечего печь или по ним нельзя ходить
// (причина в error).
YQLORA_IMPORT_API std::optional<NavigationMeshData> bakeNavigation(
    const NavigationBakeInput& input,
    std::string& error,
    const std::atomic<bool>* cancel = nullptr,
    const std::function<void(float)>& progress = {}
);

// Сразу собрать и запечь: для кода и тестов.
YQLORA_IMPORT_API std::optional<NavigationMeshData> bakeNavigation(
    Scene& scene,
    const NavigationRegion3D& region,
    std::string& error
);

} // namespace yqlora
