#include "yqlora/editor/AudioGizmoLines.hpp"

#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace yqlora::editor {

namespace {

const Quat kIdentity(1.0f, 0.0f, 0.0f, 0.0f);
// Рёбер от узла до края конуса.
constexpr int kConeEdges = 4;
// Длина конуса без minDistance, метры.
constexpr float kDefaultConeLength = 1.0f;
// Без масштаба по оси край не делится на ноль.
constexpr float kMinScale = 1e-4f;

// Окружность конуса с полным углом angle (градусы) на расстоянии length по -Z.
void coneRim(DebugLines& lines, float angle, float length, const DebugPen& pen, bool edges)
{
    const float half = glm::radians(std::min(angle, kFullConeAngle) * 0.5f);
    // Конус шире полусферы - окружность позади узла.
    const float along = length * std::cos(half);
    const float radius = length * std::sin(half);
    const Vec3 center(0.0f, 0.0f, -along);
    // Окружность построителя лежит вокруг Y; конусу нужна вокруг Z.
    const Quat facingZ = glm::angleAxis(glm::half_pi<float>(), Vec3(1.0f, 0.0f, 0.0f));
    lines.circle(center, facingZ, radius, pen);
    if (!edges) {
        return;
    }
    constexpr float kFullTurn = 2.0f * std::numbers::pi_v<float>;
    for (int i = 0; i < kConeEdges; ++i) {
        const float turn = kFullTurn * static_cast<float>(i) / kConeEdges;
        lines.line(Vec3(0.0f), center + Vec3(std::cos(turn), std::sin(turn), 0.0f) * radius, pen);
    }
}

} // namespace

DebugLines spatialSoundLines(const SpatialSound& sound)
{
    DebugLines lines;
    const DebugPen pen;
    const SpatialSound clamped = yqlora::clamped(sound);
    lines.sphere(Vec3(0.0f), clamped.minDistance, pen);
    lines.sphere(Vec3(0.0f), clamped.maxDistance, pen);
    if (clamped.coneOuterAngle < kFullConeAngle || clamped.coneInnerAngle < kFullConeAngle) {
        const float length = clamped.minDistance > 0.0f ? clamped.minDistance : kDefaultConeLength;
        coneRim(lines, clamped.coneInnerAngle, length, pen, false);
        coneRim(lines, clamped.coneOuterAngle, length, pen, true);
    }

    return lines;
}

DebugLines zoneShapeLines(const ZoneShape& shape, const Vec3& scale)
{
    DebugLines lines;
    const DebugPen pen;
    const Vec3 edge = Vec3(std::max(shape.blendDistance, 0.0f)) / glm::max(glm::abs(scale), Vec3(kMinScale));
    switch (shape.type) {
    case ZoneShapeType::Global: break;
    case ZoneShapeType::Box: {
        const Vec3 half = glm::max(shape.size, Vec3(0.0f)) * 0.5f;
        lines.box(Vec3(0.0f), half, kIdentity, pen);
        if (shape.blendDistance > 0.0f) {
            lines.box(Vec3(0.0f), half + edge, kIdentity, pen);
        }
        break;
    }
    case ZoneShapeType::Sphere: {
        const float radius = std::max(shape.radius, 0.0f);
        lines.sphere(Vec3(0.0f), radius, pen);
        if (shape.blendDistance > 0.0f) {
            // Неравномерный масштаб растягивает шар в эллипсоид: край - по
            // самой длинной оси.
            lines.sphere(Vec3(0.0f), radius + std::min({edge.x, edge.y, edge.z}), pen);
        }
        break;
    }
    }

    return lines;
}

DebugLines probeBoxLines(const Vec3& size)
{
    DebugLines lines;
    lines.box(Vec3(0.0f), glm::max(size, Vec3(0.0f)) * 0.5f, kIdentity, DebugPen{});

    return lines;
}

} // namespace yqlora::editor
