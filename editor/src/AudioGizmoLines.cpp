#include "yqlora/editor/AudioGizmoLines.hpp"

#include "yqlora/audio/SpatialSound.hpp"

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace yqlora::editor {

namespace {

// Рёбер от узла до края конуса.
constexpr int kConeEdges = 4;
// Длина конуса без minDistance, метры.
constexpr float kDefaultConeLength = 1.0f;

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

} // namespace yqlora::editor
