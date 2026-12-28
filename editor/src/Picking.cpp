#include "yqlora/editor/Picking.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/editor/ViewportProjection.hpp"
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/Light3D.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/NodeTree.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/terrain/Terrain.hpp"

#include <glm/geometric.hpp>

#include <limits>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace yqlora::editor {

namespace {

// Пересечение луча с треугольником (алгоритм Мёллера - Трумбора).
// Возвращает t точки пересечения; обе стороны треугольника считаются.
std::optional<float> intersect(const Ray& ray, const Vec3& a, const Vec3& b, const Vec3& c)
{
    constexpr float kEpsilon = 1e-7f;
    const Vec3 edge1 = b - a;
    const Vec3 edge2 = c - a;
    const Vec3 p = glm::cross(ray.direction, edge2);
    const float determinant = glm::dot(edge1, p);
    if (std::abs(determinant) < kEpsilon) {
        return std::nullopt; // луч параллелен треугольнику
    }
    const float inverse = 1.0f / determinant;
    const Vec3 s = ray.origin - a;
    const float u = glm::dot(s, p) * inverse;
    if (u < 0.0f || u > 1.0f) {
        return std::nullopt;
    }
    const Vec3 q = glm::cross(s, edge1);
    const float v = glm::dot(ray.direction, q) * inverse;
    if (v < 0.0f || u + v > 1.0f) {
        return std::nullopt;
    }
    const float t = glm::dot(edge2, q) * inverse;

    return t > kEpsilon ? std::optional<float>(t) : std::nullopt;
}

// Ближайшее пересечение луча со сферой; t в единицах направления луча, как у треугольников.
std::optional<float> intersectSphere(const Ray& ray, const Vec3& center, float radius)
{
    const Vec3 offset = ray.origin - center;
    const float a = glm::dot(ray.direction, ray.direction);
    const float b = glm::dot(offset, ray.direction);
    const float c = glm::dot(offset, offset) - radius * radius;
    const float discriminant = b * b - a * c;
    if (discriminant < 0.0f || a == 0.0f) {
        return std::nullopt;
    }
    const float root = std::sqrt(discriminant);
    const float nearT = (-b - root) / a;
    const float farT = (-b + root) / a;
    if (nearT > 0.0f) {
        return nearT;
    }

    return farT > 0.0f ? std::optional<float>(farT) : std::nullopt;
}

// Задевает ли луч границы (метод плит). Луч, параллельный плите, задевает,
// только если начинается между её плоскостями.
bool hitsBounds(const Ray& ray, const Bounds& bounds)
{
    float nearT = 0.0f;
    float farT = std::numeric_limits<float>::max();
    for (int axis = 0; axis < Vec3::length(); ++axis) {
        if (ray.direction[axis] == 0.0f) {
            if (ray.origin[axis] < bounds.min[axis] || ray.origin[axis] > bounds.max[axis]) {
                return false;
            }
            continue;
        }
        float t1 = (bounds.min[axis] - ray.origin[axis]) / ray.direction[axis];
        float t2 = (bounds.max[axis] - ray.origin[axis]) / ray.direction[axis];
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        nearT = std::max(nearT, t1);
        farT = std::min(farT, t2);
        if (nearT > farT) {
            return false;
        }
    }

    return true;
}

struct Hit {
    NodeId node = 0;
    float t = 0.0f;
    // Нормаль поверхности в мире; у камеры и света - нулевая.
    Vec3 normal{0.0f};
    std::size_t submesh = 0;
};

void keepNearest(
    std::optional<Hit>& best,
    NodeId node,
    std::optional<float> t,
    const Vec3& normal = Vec3(0.0f),
    std::size_t submesh = 0
)
{
    if (t && (!best || *t < best->t)) {
        best = Hit{node, *t, normal, submesh};
    }
}

// Подмеш, которому принадлежит индекс firstIndex треугольника.
std::size_t submeshOf(const MeshData& mesh, std::size_t firstIndex)
{
    for (std::size_t i = 0; i < mesh.submeshes.size(); ++i) {
        const SubMesh& submesh = mesh.submeshes[i];
        if (firstIndex >= submesh.firstIndex && firstIndex < submesh.firstIndex + submesh.indexCount) {
            return i;
        }
    }

    return 0;
}

// Камеры и свет - узлы, а не компоненты, поэтому их ищем по дереву.
void pickHandles(const Node& node, const Ray& worldRay, std::optional<Hit>& best)
{
    // Неактивную ветку не видно, и выбрать её можно только в дереве.
    if (!node.activeInHierarchy()) {
        return;
    }
    const auto* handle = dynamic_cast<const Node3D*>(&node);
    if (handle && (dynamic_cast<const Camera3D*>(handle) || dynamic_cast<const Light3D*>(handle))) {
        keepNearest(best, handle->id(), intersectSphere(worldRay, handle->worldPosition(), kHandlePickRadius));
    }
    for (const auto& child : node.children()) {
        pickHandles(*child, worldRay, best);
    }
}

void pickMesh(const Node3D& node, const MeshData& mesh, const Ray& worldRay, std::optional<Hit>& best)
{
    // Луч переводим в координаты меша, а не меш в мир. Направление
    // не нормализуем: тогда t в локальных координатах тот же, что в мире,
    // и попадания в разные объекты можно сравнивать.
    const Mat4 toLocal = glm::inverse(node.worldMatrix());
    const Ray localRay{Vec3(toLocal * Vec4(worldRay.origin, 1.0f)), Vec3(toLocal * Vec4(worldRay.direction, 0.0f))};
    if (!hitsBounds(localRay, mesh.bounds)) {
        return;
    }
    // Нормали переводятся обратной транспонированной матрицей: так они
    // остаются перпендикулярны поверхности и при неравномерном масштабе.
    const Mat3 normalToWorld = glm::transpose(Mat3(toLocal));
    for (std::size_t i = 0; i + MeshData::kTriangleCorners <= mesh.indices.size(); i += MeshData::kTriangleCorners) {
        const Vec3& a = mesh.vertices[mesh.indices[i]].position;
        const Vec3& b = mesh.vertices[mesh.indices[i + 1]].position;
        const Vec3& c = mesh.vertices[mesh.indices[i + 2]].position;
        if (const auto t = intersect(localRay, a, b, c); t && (!best || *t < best->t)) {
            const Vec3 normal = normalToWorld * glm::cross(b - a, c - a);
            const float length = glm::length(normal);
            keepNearest(best, node.id(), t, length > 0.0f ? normal / length : Vec3(0.0f), submeshOf(mesh, i));
        }
    }
}

// Каждый включённый MeshRenderer с загруженным мешем на Node3D.
template <typename Visit>
void forEachMesh(const Scene& scene, Visit&& visit)
{
    ResourceCache& resources = scene.services().resources();
    for (const MeshRenderer* renderer : scene.components<MeshRenderer>()) {
        if (!renderer->activeAndEnabled()) {
            continue;
        }
        const auto* node = dynamic_cast<const Node3D*>(renderer->owner());
        if (const MeshData* mesh = resources.find<MeshData>(renderer->drawnMesh().id); node && mesh) {
            visit(*node, *mesh);
        }
    }
}

// Ландшафты сцены: луч по их земле (мимо дыр), без физики.
constexpr float kTerrainPickDistance = 20000.0f;

void pickTerrains(const Scene& scene, const Ray& ray, const Node* skip, std::optional<Hit>& best)
{
    const float length = glm::length(ray.direction);
    if (length <= 0.0f) {
        return;
    }
    for (const Terrain* terrain : scene.components<Terrain>()) {
        if (!terrain->activeAndEnabled() || (skip && isInBranch(*skip, *terrain->owner()))) {
            continue;
        }
        if (const auto hit = terrain->raycast(ray.origin, ray.direction, kTerrainPickDistance)) {
            keepNearest(best, terrain->owner()->id(), hit->distance / length, hit->normal);
        }
    }
}

} // namespace

NodeId pickNode(const Scene& scene, const Ray& ray)
{
    if (!scene.root()) {
        return 0;
    }
    std::optional<Hit> best;
    pickHandles(*scene.root(), ray, best);
    forEachMesh(scene, [&](const Node3D& node, const MeshData& mesh) {
        pickMesh(node, mesh, ray, best);
    });
    pickTerrains(scene, ray, nullptr, best);
    if (!best) {
        return 0;
    }
    // Созданное кодом выбирается через своего владельца.
    const Node* picked = scene.find(best->node);
    while (picked && picked->generated() && picked->parent()) {
        picked = picked->parent();
    }

    return picked ? picked->id() : best->node;
}

std::optional<SurfaceHit> raycastSurfaces(const Scene& scene, const Ray& ray, const Node* skip)
{
    std::optional<Hit> best;
    forEachMesh(scene, [&](const Node3D& node, const MeshData& mesh) {
        if (!skip || !isInBranch(*skip, node)) {
            pickMesh(node, mesh, ray, best);
        }
    });
    pickTerrains(scene, ray, skip, best);
    if (!best) {
        return std::nullopt;
    }

    return SurfaceHit{best->node, ray.at(best->t), best->normal, best->submesh};
}

std::optional<ScreenVertex> nearestVertex(
    const Scene& scene,
    const Mat4& viewProjection,
    const Vec2& viewportSize,
    const Vec2& point,
    const VertexFilter& filter
)
{
    std::optional<ScreenVertex> best;
    forEachMesh(scene, [&](const Node3D& node, const MeshData& mesh) {
        if (!filter(node)) {
            return;
        }
        const Mat4 toClip = viewProjection * node.worldMatrix();
        for (const Vertex& vertex : mesh.vertices) {
            const auto screen = projectToViewport(toClip, vertex.position, viewportSize);
            if (!screen) {
                continue;
            }
            const float distance = glm::length(*screen - point);
            if (!best || distance < best->screenDistance) {
                best = ScreenVertex{node.toWorld(vertex.position), distance};
            }
        }
    });

    return best;
}

std::optional<Vec3> rayPlane(const Ray& ray, const Vec3& point, const Vec3& normal)
{
    const float along = glm::dot(ray.direction, normal);
    if (along == 0.0f) {
        return std::nullopt;
    }
    const float t = glm::dot(point - ray.origin, normal) / along;
    if (t <= 0.0f) {
        return std::nullopt;
    }

    return ray.at(t);
}

Vec3 placementPoint(const Ray& ray)
{
    const Vec3 direction = glm::normalize(ray.direction);
    const Ray unit{ray.origin, direction};
    // Плоскость земли y = 0.
    if (const auto ground = rayPlane(unit, Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f));
        ground && glm::length(*ground - ray.origin) <= kMaxPlacementDistance) {
        return *ground;
    }

    return ray.origin + direction * kPlacementDistance;
}

} // namespace yqlora::editor
