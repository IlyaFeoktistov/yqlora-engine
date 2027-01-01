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

std::vector<Vec3> clothParticleNormals(const ClothMesh& cloth, std::span<const Vec3> local)
{
    std::vector<Vec3> normals(cloth.positions.size(), Vec3(0.0f));
    for (const auto& triangle : cloth.triangles) {
        const Vec3 face = glm::cross(local[triangle[1]] - local[triangle[0]], local[triangle[2]] - local[triangle[0]]);
        for (const std::uint32_t particle : triangle) {
            normals[particle] += face;
        }
    }
    for (Vec3& normal : normals) {
        const float length = glm::length(normal);
        normal = length > math::kEpsilon ? normal / length : Vec3(0.0f, 1.0f, 0.0f);
    }

    return normals;
}

void poseClothVertices(const ClothMesh& cloth, std::span<const Vec3> local, MeshData& drawn)
{
    const std::vector<Vec3> normals = clothParticleNormals(cloth, local);
    const std::size_t count = std::min(drawn.vertices.size(), cloth.particleOf.size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint32_t particle = cloth.particleOf[i];
        Vertex& vertex = drawn.vertices[i];
        vertex.position = local[particle];
        vertex.normal = normals[particle];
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

namespace {

// Рамка точки с барицентрическими координатами barycentric на треугольнике:
// начало, ось вдоль первого ребра без части по нормали, нормаль и третья ось.
struct PointFrame {
    Vec3 origin;
    Vec3 axis;
    Vec3 normal;
    Vec3 side;

    Vec3 toFrame(const Vec3& vector) const
    {
        return {glm::dot(vector, axis), glm::dot(vector, normal), glm::dot(vector, side)};
    }

    Vec3 fromFrame(const Vec3& local) const
    {
        return axis * local.x + normal * local.y + side * local.z;
    }
};

PointFrame frameAt(
    const std::array<std::uint32_t, 3>& triangle,
    const Vec3& barycentric,
    std::span<const Vec3> points,
    std::span<const Vec3> normals
)
{
    PointFrame frame;
    frame.origin = Vec3(0.0f);
    Vec3 normal(0.0f);
    for (std::size_t corner = 0; corner < MeshData::kTriangleCorners; ++corner) {
        frame.origin += points[triangle[corner]] * barycentric[static_cast<int>(corner)];
        normal += normals[triangle[corner]] * barycentric[static_cast<int>(corner)];
    }
    const Vec3 edge = points[triangle[1]] - points[triangle[0]];
    const Vec3 face = glm::cross(edge, points[triangle[2]] - points[triangle[0]]);
    // Нормали частиц смотрят в разные стороны (складка) - берётся грань.
    frame.normal = glm::length(normal) > math::kEpsilon ? glm::normalize(normal) : glm::normalize(face);
    const Vec3 flat = edge - frame.normal * glm::dot(frame.normal, edge);
    frame.axis = glm::length(flat) > math::kEpsilon ? glm::normalize(flat) : glm::normalize(edge);
    frame.side = glm::cross(frame.axis, frame.normal);

    return frame;
}

// Ближайшая к point точка треугольника (a, b, c) барицентрическими
// координатами (Ericson, "Real-Time Collision Detection", 5.1.5).
Vec3 closestBarycentric(const Vec3& point, const Vec3& a, const Vec3& b, const Vec3& c)
{
    const Vec3 ab = b - a;
    const Vec3 ac = c - a;
    const Vec3 ap = point - a;
    const float d1 = glm::dot(ab, ap);
    const float d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        return {1.0f, 0.0f, 0.0f};
    }
    const Vec3 bp = point - b;
    const float d3 = glm::dot(ab, bp);
    const float d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        return {0.0f, 1.0f, 0.0f};
    }
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);

        return {1.0f - v, v, 0.0f};
    }
    const Vec3 cp = point - c;
    const float d5 = glm::dot(ab, cp);
    const float d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        return {0.0f, 0.0f, 1.0f};
    }
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);

        return {1.0f - w, 0.0f, w};
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));

        return {0.0f, 1.0f - w, w};
    }
    const float denominator = 1.0f / (va + vb + vc);
    const float v = vb * denominator;
    const float w = vc * denominator;

    return {1.0f - v - w, v, w};
}

} // namespace

ClothBinding bindClothMesh(const ClothMesh& sim, const MeshData& render)
{
    ClothBinding binding;
    if (sim.triangles.empty()) {
        return binding;
    }
    const std::vector<Vec3> normals = clothParticleNormals(sim, sim.positions);
    // Шар вокруг каждого треугольника: дальний треугольник отбрасывается
    // без поиска точки на нём.
    std::vector<Vec4> spheres;
    spheres.reserve(sim.triangles.size());
    for (const auto& triangle : sim.triangles) {
        const Vec3 center = (sim.positions[triangle[0]] + sim.positions[triangle[1]] + sim.positions[triangle[2]])
                            / 3.0f;
        float radius = 0.0f;
        for (const std::uint32_t corner : triangle) {
            radius = std::max(radius, glm::length(sim.positions[corner] - center));
        }
        spheres.emplace_back(center, radius);
    }
    binding.vertices.reserve(render.vertices.size());
    for (const Vertex& vertex : render.vertices) {
        ClothBinding::Attach best;
        float bestDistance = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < sim.triangles.size(); ++i) {
            if (glm::length(vertex.position - Vec3(spheres[i])) - spheres[i].w >= bestDistance) {
                continue;
            }
            const auto& triangle = sim.triangles[i];
            const Vec3 barycentric = closestBarycentric(
                vertex.position,
                sim.positions[triangle[0]],
                sim.positions[triangle[1]],
                sim.positions[triangle[2]]
            );
            const Vec3 closest = sim.positions[triangle[0]] * barycentric.x + sim.positions[triangle[1]] * barycentric.y
                                 + sim.positions[triangle[2]] * barycentric.z;
            const float distance = glm::length(vertex.position - closest);
            if (distance < bestDistance) {
                bestDistance = distance;
                best.triangle = static_cast<std::uint32_t>(i);
                best.barycentric = barycentric;
            }
        }
        const PointFrame frame = frameAt(sim.triangles[best.triangle], best.barycentric, sim.positions, normals);
        best.offset = frame.toFrame(vertex.position - frame.origin);
        best.normal = frame.toFrame(vertex.normal);
        best.tangent = frame.toFrame(Vec3(vertex.tangent));
        binding.vertices.push_back(best);
    }

    return binding;
}

void poseBoundVertices(const ClothMesh& sim, const ClothBinding& binding, std::span<const Vec3> local, MeshData& drawn)
{
    const std::vector<Vec3> normals = clothParticleNormals(sim, local);
    const std::size_t count = std::min(drawn.vertices.size(), binding.vertices.size());
    for (std::size_t i = 0; i < count; ++i) {
        const ClothBinding::Attach& attach = binding.vertices[i];
        const PointFrame frame = frameAt(sim.triangles[attach.triangle], attach.barycentric, local, normals);
        Vertex& vertex = drawn.vertices[i];
        vertex.position = frame.origin + frame.fromFrame(attach.offset);
        vertex.normal = frame.fromFrame(attach.normal);
        vertex.tangent = Vec4(frame.fromFrame(attach.tangent), vertex.tangent.w);
    }
    drawn.bounds = computeBounds(drawn.vertices);
}

} // namespace yqlora
