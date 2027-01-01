#include "yqlora/editor/ShapeGizmoLines.hpp"

#include "yqlora/scene/ZoneShape.hpp"

#include <glm/common.hpp>

#include <algorithm>

namespace yqlora::editor {

namespace {

const Quat kIdentity(1.0f, 0.0f, 0.0f, 0.0f);
// Без масштаба по оси край не делится на ноль.
constexpr float kMinScale = 1e-4f;

} // namespace

DebugLines zoneShapeLines(const ZoneShape& shape, const Vec3& scale)
{
    DebugLines lines;
    const DebugPen pen;
    const DebugPen edgePen{.color = Vec4(1.0f, 1.0f, 1.0f, kZoneBlendEdgeAlpha)};
    const Vec3 edge = Vec3(std::max(shape.blendDistance, 0.0f)) / glm::max(glm::abs(scale), Vec3(kMinScale));
    switch (shape.type) {
    case ZoneShapeType::Global: break;
    case ZoneShapeType::Box: {
        const Vec3 half = glm::max(shape.size, Vec3(0.0f)) * 0.5f;
        lines.box(Vec3(0.0f), half, kIdentity, pen);
        if (shape.blendDistance > 0.0f) {
            lines.box(Vec3(0.0f), half + edge, kIdentity, edgePen);
        }
        break;
    }
    case ZoneShapeType::Sphere: {
        const float radius = std::max(shape.radius, 0.0f);
        lines.sphere(Vec3(0.0f), radius, pen);
        if (shape.blendDistance > 0.0f) {
            // Неравномерный масштаб растягивает шар в эллипсоид: край - по
            // самой длинной оси.
            lines.sphere(Vec3(0.0f), radius + std::min({edge.x, edge.y, edge.z}), edgePen);
        }
        break;
    }
    }

    return lines;
}

DebugLines boxLines(const Vec3& size)
{
    DebugLines lines;
    lines.box(Vec3(0.0f), glm::max(size, Vec3(0.0f)) * 0.5f, kIdentity, DebugPen{});

    return lines;
}

DebugLines decalLines(const Vec3& size)
{
    DebugLines lines = boxLines(size);
    const float depth = std::max(size.z, 0.0f);
    lines.arrow(Vec3(0.0f, 0.0f, depth * 0.5f), Vec3(0.0f, 0.0f, -depth * 0.5f), DebugPen{});

    return lines;
}

DebugLines windArrowLines(float speed, bool radial)
{
    DebugLines lines;
    if (speed == 0.0f) {
        return lines;
    }
    if (!radial) {
        lines.arrow(Vec3(0.0f), math::kWorldForward * speed, DebugPen{});

        return lines;
    }
    for (int axis = 0; axis < 3; ++axis) {
        for (const float side : {-1.0f, 1.0f}) {
            Vec3 direction(0.0f);
            direction[axis] = side;
            // От края центра, а не из точки: у тянущей внутрь стрелки остриё в центре.
            const Vec3 from = speed > 0.0f ? Vec3(0.0f) : -direction * speed;
            lines.arrow(from, from + direction * speed, DebugPen{});
        }
    }

    return lines;
}

} // namespace yqlora::editor
