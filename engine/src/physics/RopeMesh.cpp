#include "yqlora/physics/RopeMesh.hpp"

#include "yqlora/physics/Rope.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/ext/scalar_constants.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace yqlora {

namespace {

// Любое единичное направление поперёк direction.
Vec3 anyAcross(const Vec3& direction)
{
    const Vec3 helper = std::abs(direction.y) < 0.9f ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(1.0f, 0.0f, 0.0f);

    return glm::normalize(glm::cross(direction, helper));
}

// Направления линии в точках: среднее соседних отрезков.
std::vector<Vec3> tangentsOf(std::span<const Vec3> points)
{
    std::vector<Vec3> tangents(points.size(), Vec3(0.0f, 0.0f, -1.0f));
    for (std::size_t i = 0; i < points.size(); ++i) {
        const Vec3 before = i > 0 ? points[i] - points[i - 1] : Vec3(0.0f);
        const Vec3 after = i + 1 < points.size() ? points[i + 1] - points[i] : Vec3(0.0f);
        const Vec3 sum = before + after;
        if (glm::length(sum) > math::kEpsilon) {
            tangents[i] = glm::normalize(sum);
        } else if (i > 0) {
            tangents[i] = tangents[i - 1];
        }
    }

    return tangents;
}

void addCap(MeshData& mesh, const Vec3& center, const Vec3& outward, const Vec3& across, float radius, int sides)
{
    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    const Vec3 side = glm::cross(outward, across);
    mesh.vertices.push_back({center, outward, Vec2(0.5f), Vec4(across, 1.0f)});
    for (int k = 0; k <= sides; ++k) {
        const float angle = glm::two_pi<float>() * static_cast<float>(k) / static_cast<float>(sides);
        const Vec3 offset = across * std::cos(angle) + side * std::sin(angle);
        const Vec2 uv = Vec2(0.5f) + 0.5f * Vec2(std::cos(angle), std::sin(angle));
        mesh.vertices.push_back({center + offset * radius, outward, uv, Vec4(across, 1.0f)});
    }
    for (int k = 0; k < sides; ++k) {
        const auto ring = base + 1 + static_cast<std::uint32_t>(k);
        // Против часовой стрелки, если смотреть снаружи (вдоль -outward).
        mesh.indices.insert(mesh.indices.end(), {base, ring, ring + 1});
    }
}

} // namespace

std::vector<Vec3> ropeRestPoints(const Rope& rope)
{
    const auto* node = dynamic_cast<const Node3D*>(rope.owner());
    if (!node || !node->scene()) {
        return {};
    }
    const Vec3 start = node->worldPosition();
    const Vec3 end = rope.pinEnd() ? Vec3(node->worldMatrix() * Vec4(rope.endPosition(), 1.0f))
                                   : start + node->worldForward() * rope.length();
    const int segments = rope.segments();
    std::vector<Vec3> points;
    points.reserve(static_cast<std::size_t>(segments) + 1);
    for (int i = 0; i <= segments; ++i) {
        points.push_back(glm::mix(start, end, static_cast<float>(i) / static_cast<float>(segments)));
    }

    return points;
}

MeshData ropeTube(std::span<const Vec3> points, float radius, int sides)
{
    MeshData mesh;
    if (points.size() < 2 || sides < kMinRopeSides) {
        return mesh;
    }
    const std::vector<Vec3> tangents = tangentsOf(points);
    const float circumference = glm::two_pi<float>() * radius;
    const auto ring = static_cast<std::uint32_t>(sides) + 1;
    // Рамка переносится вдоль линии поворотом от прежней касательной к новой:
    // трубка не скручивается на изгибах.
    Vec3 across = anyAcross(tangents.front());
    const Vec3 firstAcross = across;
    float along = 0.0f;
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (i > 0) {
            along += glm::length(points[i] - points[i - 1]);
            const Vec3 bent = glm::rotation(tangents[i - 1], tangents[i]) * across;
            const Vec3 flat = bent - tangents[i] * glm::dot(bent, tangents[i]);
            across = glm::length(flat) > math::kEpsilon ? glm::normalize(flat) : anyAcross(tangents[i]);
        }
        const Vec3 side = glm::cross(tangents[i], across);
        for (std::uint32_t k = 0; k < ring; ++k) {
            const float share = static_cast<float>(k) / static_cast<float>(sides);
            const float angle = glm::two_pi<float>() * share;
            const Vec3 normal = across * std::cos(angle) + side * std::sin(angle);
            const Vec3 grows = glm::normalize(-across * std::sin(angle) + side * std::cos(angle));
            mesh.vertices.push_back(
                {points[i] + normal * radius, normal, Vec2(share, along / circumference), Vec4(grows, 1.0f)}
            );
        }
    }
    for (std::uint32_t i = 0; i + 1 < points.size(); ++i) {
        for (std::uint32_t k = 0; k < static_cast<std::uint32_t>(sides); ++k) {
            const std::uint32_t a = i * ring + k;
            const std::uint32_t b = a + ring;
            // Против часовой стрелки снаружи: по окружности, потом вдоль.
            mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
    addCap(mesh, points.front(), -tangents.front(), firstAcross, radius, sides);
    addCap(mesh, points.back(), tangents.back(), across, radius, sides);
    finishSingleMaterial(mesh);

    return mesh;
}

Vec3 pointAlong(std::span<const Vec3> points, float t)
{
    if (points.empty()) {
        return Vec3(0.0f);
    }
    float total = 0.0f;
    for (std::size_t i = 1; i < points.size(); ++i) {
        total += glm::length(points[i] - points[i - 1]);
    }
    float left = std::clamp(t, 0.0f, 1.0f) * total;
    for (std::size_t i = 1; i < points.size(); ++i) {
        const float piece = glm::length(points[i] - points[i - 1]);
        if (left <= piece && piece > 0.0f) {
            return glm::mix(points[i - 1], points[i], left / piece);
        }
        left -= piece;
    }

    return points.back();
}

} // namespace yqlora
