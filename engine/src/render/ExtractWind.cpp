#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/scene/Node3D.hpp"
#include "yqlora/wind/WindSystem.hpp"
#include "yqlora/wind/WindZone.hpp"

#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

#include <algorithm>

namespace yqlora {

namespace {

// Как далеко камера от формы зоны, примерно: от середины узла минус
// размер формы. Глобальная - ближе всех.
float distanceToZone(const WindZone& zone, const Node3D& node, const Vec3& camera)
{
    const ZoneShape& shape = zone.shape;
    if (shape.type == ZoneShapeType::Global) {
        return -1.0f;
    }
    const float reach = shape.type == ZoneShapeType::Sphere ? shape.radius : glm::length(shape.size) * 0.5f;

    return std::max(glm::length(camera - node.worldPosition()) - reach - shape.blendDistance, 0.0f);
}

} // namespace

std::vector<WindZoneData> extractWind(const WindSystem& wind, const Vec3& camera)
{
    struct Candidate {
        const WindZone* zone = nullptr;
        float distance = 0.0f;
    };
    std::vector<Candidate> candidates;
    for (const WindZone* zone : wind.zones()) {
        if (zone->activeAndEnabled() && zone->speed != 0.0f) {
            const auto& node = static_cast<const Node3D&>(*zone->owner());
            candidates.push_back({zone, distanceToZone(*zone, node, camera)});
        }
    }
    std::ranges::stable_sort(candidates, {}, &Candidate::distance);
    if (candidates.size() > kMaxWindZones) {
        candidates.resize(kMaxWindZones);
    }

    std::vector<WindZoneData> result;
    result.reserve(candidates.size());
    for (const Candidate& candidate : candidates) {
        const WindZone& zone = *candidate.zone;
        const Mat4& world = static_cast<const Node3D&>(*zone.owner()).worldMatrix();
        result.push_back({
            .localToWorld = world,
            .worldToLocal = glm::inverse(world),
            .shape = zone.shape,
            .speed = zone.speed,
            .radial = zone.radial,
            .turbulence = zone.turbulence,
            .turbulenceScale = zone.turbulenceScale,
            .gustStrength = zone.gustStrength,
            .gustFrequency = zone.gustFrequency,
            .gustScale = zone.gustScale,
            .seed = zone.seed(),
        });
    }

    return result;
}

} // namespace yqlora
