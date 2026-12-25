#include "yqlora/scene/ZoneShape.hpp"

#include "yqlora/scene/Node3D.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>

namespace yqlora {

namespace {

// Ближайшая к local точка формы в осях узла; сама local, если она внутри.
Vec3 closestLocalPoint(const ZoneShape& shape, const Vec3& local)
{
    if (shape.type == ZoneShapeType::Box) {
        const Vec3 half = glm::max(shape.size, Vec3(0.0f)) * 0.5f;

        return glm::clamp(local, -half, half);
    }
    const float radius = std::max(shape.radius, 0.0f);
    const float length = glm::length(local);

    return length <= radius ? local : local * (radius / length);
}

} // namespace

float zoneWeight(const ZoneShape& shape, const Node3D& node, const Vec3& point)
{
    if (shape.type == ZoneShapeType::Global) {
        return 1.0f;
    }
    // Ближайшая точка ищется в осях узла, расстояние до неё - в мире: так
    // масштаб узла растягивает форму, а край остаётся в метрах.
    const Vec3 local = node.toLocal(point);
    const Vec3 closest = closestLocalPoint(shape, local);
    if (closest == local) {
        return 1.0f;
    }
    if (shape.blendDistance <= 0.0f) {
        return 0.0f;
    }
    const float distance = glm::length(point - node.toWorld(closest));

    return std::clamp(1.0f - distance / shape.blendDistance, 0.0f, 1.0f);
}

} // namespace yqlora
