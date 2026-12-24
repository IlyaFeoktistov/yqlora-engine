#include "yqlora/particles/MeshSurfaces.hpp"

#include "yqlora/math/Random.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace yqlora {

void MeshSurfaces::measure(const MeshData& mesh, Entry& entry)
{
    entry.areas.clear();
    float total = 0.0f;
    for (std::size_t i = 0; i + MeshData::kTriangleCorners <= mesh.indices.size(); i += MeshData::kTriangleCorners) {
        const Vec3& a = mesh.vertices[mesh.indices[i]].position;
        const Vec3& b = mesh.vertices[mesh.indices[i + 1]].position;
        const Vec3& c = mesh.vertices[mesh.indices[i + 2]].position;
        // Удвоенная площадь: важны только доли.
        total += glm::length(glm::cross(b - a, c - a));
        entry.areas.push_back(total);
    }
}

std::optional<SurfacePoint> MeshSurfaces::sample(ResourceCache& resources, ResourceId mesh, Random& random)
{
    const LoadedData<MeshData> data = resources.get<MeshData>(mesh);
    if (!data) {
        return std::nullopt;
    }
    Entry& entry = m_entries[mesh];
    if (entry.revision != data.revision) {
        entry.revision = data.revision;
        measure(*data.data, entry);
    }
    if (entry.areas.empty() || entry.areas.back() <= 0.0f) {
        return std::nullopt;
    }
    const float pick = random.unit() * entry.areas.back();
    const auto found = std::upper_bound(entry.areas.begin(), entry.areas.end(), pick);
    const auto triangle = static_cast<std::size_t>(std::min(found, entry.areas.end() - 1) - entry.areas.begin());
    const std::size_t first = triangle * MeshData::kTriangleCorners;
    const Vertex& a = data.data->vertices[data.data->indices[first]];
    const Vertex& b = data.data->vertices[data.data->indices[first + 1]];
    const Vertex& c = data.data->vertices[data.data->indices[first + 2]];
    // Отражение точек за диагональю квадрата u + v > 1 обратно в треугольник
    // сохраняет равномерность.
    float u = random.unit();
    float v = random.unit();
    if (u + v > 1.0f) {
        u = 1.0f - u;
        v = 1.0f - v;
    }
    const float w = 1.0f - u - v;
    const Vec3 normal = a.normal * w + b.normal * u + c.normal * v;
    const float length = glm::length(normal);

    return SurfacePoint{
        .position = a.position * w + b.position * u + c.position * v,
        .normal = length > 0.0f ? normal / length : Vec3(0.0f, 1.0f, 0.0f),
    };
}

} // namespace yqlora
