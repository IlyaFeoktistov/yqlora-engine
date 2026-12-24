#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace yqlora {

class Random;
class ResourceCache;
struct MeshData;

// Точка на поверхности меша и нормаль в ней.
struct SurfacePoint {
    Vec3 position{0.0f};
    Vec3 normal{0.0f, 1.0f, 0.0f};
};

// Случайные точки на поверхности мешей, равномерно по площади: треугольник
// выбирается по накопленным площадям (поиск делением пополам), точка в нём -
// по барицентрическим координатам. Площади считаются один раз на ревизию
// меша. Только главный поток.
class MeshSurfaces {
public:
    // nullopt - меша нет, он не загружен или у него нет треугольников.
    std::optional<SurfacePoint> sample(ResourceCache& resources, ResourceId mesh, Random& random);

private:
    struct Entry {
        std::uint64_t revision = 0;
        // Удвоенная площадь треугольников с 0 по i включительно.
        std::vector<float> areas;
    };

    static void measure(const MeshData& mesh, Entry& entry);

    std::unordered_map<ResourceId, Entry> m_entries;
};

} // namespace yqlora
