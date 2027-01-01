#include "yqlora/physics/ClothMesh.hpp"

#include "yqlora/render/MeshData.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <unordered_map>

namespace yqlora {

namespace {

// Положение как биты чисел: слияние точное, без допуска, поэтому не зависит
// от того, в какую клетку сетки попала вершина.
using PositionKey = std::array<std::uint32_t, 3>;

struct PositionKeyHash {
    std::size_t operator()(const PositionKey& key) const
    {
        std::size_t hash = 0;
        for (const std::uint32_t part : key) {
            // Смешивание как в boost::hash_combine.
            hash ^= std::hash<std::uint32_t>{}(part) + 0x9e3779b9u + (hash << 6) + (hash >> 2);
        }

        return hash;
    }
};

PositionKey keyOf(const Vec3& position)
{
    // + 0.0f превращает -0 в +0: у них разные биты, но одно место.
    return {
        std::bit_cast<std::uint32_t>(position.x + 0.0f),
        std::bit_cast<std::uint32_t>(position.y + 0.0f),
        std::bit_cast<std::uint32_t>(position.z + 0.0f),
    };
}

float triangleArea(const Vec3& a, const Vec3& b, const Vec3& c)
{
    return 0.5f * glm::length(glm::cross(b - a, c - a));
}

} // namespace

ClothMesh weldClothMesh(const MeshData& mesh)
{
    ClothMesh cloth;
    cloth.particleOf.reserve(mesh.vertices.size());
    std::unordered_map<PositionKey, std::uint32_t, PositionKeyHash> particles;
    for (const Vertex& vertex : mesh.vertices) {
        const auto [found, added] = particles.try_emplace(
            keyOf(vertex.position),
            static_cast<std::uint32_t>(cloth.positions.size())
        );
        if (added) {
            cloth.positions.push_back(vertex.position);
        }
        cloth.particleOf.push_back(found->second);
    }
    const std::size_t vertexCount = mesh.vertices.size();
    for (std::size_t i = 0; i + MeshData::kTriangleCorners <= mesh.indices.size(); i += MeshData::kTriangleCorners) {
        std::array<std::uint32_t, 3> triangle{};
        bool valid = true;
        for (std::size_t corner = 0; corner < MeshData::kTriangleCorners; ++corner) {
            const std::uint32_t index = mesh.indices[i + corner];
            valid = valid && index < vertexCount;
            triangle[corner] = valid ? cloth.particleOf[index] : 0;
        }
        const bool degenerate = triangle[0] == triangle[1] || triangle[0] == triangle[2] || triangle[1] == triangle[2];
        if (valid && !degenerate) {
            cloth.triangles.push_back(triangle);
        }
    }

    return cloth;
}

std::vector<float> clothParticleMasses(const ClothMesh& cloth, std::span<const Vec3> world, float massPerSquareMeter)
{
    std::vector<float> masses(cloth.positions.size(), 0.0f);
    float lightest = std::numeric_limits<float>::max();
    for (const auto& triangle : cloth.triangles) {
        const float share = triangleArea(world[triangle[0]], world[triangle[1]], world[triangle[2]])
                            * massPerSquareMeter / static_cast<float>(MeshData::kTriangleCorners);
        for (const std::uint32_t particle : triangle) {
            masses[particle] += share;
        }
        if (share > 0.0f) {
            lightest = std::min(lightest, share);
        }
    }
    if (lightest == std::numeric_limits<float>::max()) {
        lightest = massPerSquareMeter;
    }
    for (float& mass : masses) {
        if (mass <= 0.0f) {
            mass = lightest;
        }
    }

    return masses;
}

void poseClothVertices(const ClothMesh& cloth, std::span<const Vec3> local, MeshData& drawn)
{
    // Нормаль частицы - сумма векторных произведений её треугольников:
    // большой треугольник весит больше.
    std::vector<Vec3> normals(cloth.positions.size(), Vec3(0.0f));
    for (const auto& triangle : cloth.triangles) {
        const Vec3 face = glm::cross(local[triangle[1]] - local[triangle[0]], local[triangle[2]] - local[triangle[0]]);
        for (const std::uint32_t particle : triangle) {
            normals[particle] += face;
        }
    }
    const std::size_t count = std::min(drawn.vertices.size(), cloth.particleOf.size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint32_t particle = cloth.particleOf[i];
        Vertex& vertex = drawn.vertices[i];
        vertex.position = local[particle];
        const float length = glm::length(normals[particle]);
        if (length > math::kEpsilon) {
            vertex.normal = normals[particle] / length;
        }
    }

    // Касательная - направление роста u на треугольниках вершины (по
    // вершинам отрисовки: у шва развёртка своя с каждой стороны).
    std::vector<Vec3> tangents(drawn.vertices.size(), Vec3(0.0f));
    std::vector<Vec3> bitangents(drawn.vertices.size(), Vec3(0.0f));
    for (std::size_t i = 0; i + MeshData::kTriangleCorners <= drawn.indices.size(); i += MeshData::kTriangleCorners) {
        const std::uint32_t a = drawn.indices[i];
        const std::uint32_t b = drawn.indices[i + 1];
        const std::uint32_t c = drawn.indices[i + 2];
        if (a >= count || b >= count || c >= count) {
            continue;
        }
        const Vec3 edge1 = drawn.vertices[b].position - drawn.vertices[a].position;
        const Vec3 edge2 = drawn.vertices[c].position - drawn.vertices[a].position;
        const Vec2 uv1 = drawn.vertices[b].uv0 - drawn.vertices[a].uv0;
        const Vec2 uv2 = drawn.vertices[c].uv0 - drawn.vertices[a].uv0;
        const float determinant = uv1.x * uv2.y - uv2.x * uv1.y;
        if (std::abs(determinant) <= math::kEpsilon) {
            continue;
        }
        const Vec3 tangent = (edge1 * uv2.y - edge2 * uv1.y) / determinant;
        const Vec3 bitangent = (edge2 * uv1.x - edge1 * uv2.x) / determinant;
        for (const std::uint32_t corner : {a, b, c}) {
            tangents[corner] += tangent;
            bitangents[corner] += bitangent;
        }
    }
    for (std::size_t i = 0; i < count; ++i) {
        Vertex& vertex = drawn.vertices[i];
        // Касательная без части вдоль нормали; без развёртки остаётся прежняя.
        const Vec3 flat = tangents[i] - vertex.normal * glm::dot(vertex.normal, tangents[i]);
        const float length = glm::length(flat);
        if (length <= math::kEpsilon) {
            continue;
        }
        const float handedness = glm::dot(glm::cross(vertex.normal, flat), bitangents[i]) < 0.0f ? -1.0f : 1.0f;
        vertex.tangent = Vec4(flat / length, handedness);
    }
    drawn.bounds = computeBounds(drawn.vertices);
}

} // namespace yqlora
