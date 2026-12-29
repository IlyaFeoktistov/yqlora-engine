#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/GiVolume.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

// Сетка объёма volume на узле node: пробы по углам коробки и через шаг не
// больше spacing; если их больше kMaxGiProbes, шаг растёт.
GiVolumeData giData(const GiVolume& volume, const Node3D& node)
{
    const Vec3 size = glm::max(volume.size, Vec3(kMinGiSpacing));
    float spacing = std::max(volume.spacing, kMinGiSpacing);
    IVec3 counts(2);
    for (;;) {
        counts = glm::max(IVec3(glm::ceil(size / spacing)) + 1, IVec3(2));
        if (counts.x * counts.y * counts.z <= kMaxGiProbes) {
            break;
        }
        spacing *= 1.25f;
    }

    return {
        .node = node.id(),
        .origin = node.worldPosition() - size * 0.5f,
        .spacing = size / Vec3(counts - 1),
        .counts = counts,
        .intensity = std::clamp(volume.intensity, 0.0f, kMaxGiIntensity),
        .probesPerFrame = std::clamp(volume.probesPerFrame, 1, kMaxGiProbesPerFrame),
        .refreshSeconds = std::clamp(volume.refreshSeconds, 0.0f, kMaxGiRefreshSeconds),
        .multipleBounces = volume.multipleBounces,
        .screenIntensity = std::clamp(volume.screenIntensity, 0.0f, kMaxGiIntensity),
        .screenRadius = std::clamp(volume.screenRadius, 0.0f, kMaxScreenGiRadius),
    };
}

bool contains(const GiVolumeData& gi, const Vec3& point)
{
    const Vec3 far = gi.origin + gi.spacing * Vec3(gi.counts - 1);

    return glm::all(glm::greaterThanEqual(point, gi.origin)) && glm::all(glm::lessThanEqual(point, far));
}

} // namespace

std::optional<GiVolumeData> extractGi(const RenderSystem& render, const Vec3& camera)
{
    std::optional<GiVolumeData> first;
    for (const GiVolume* volume : render.giVolumes()) {
        const auto* node = dynamic_cast<const Node3D*>(volume->owner());
        if (!node || !volume->enabled() || !node->activeInHierarchy()) {
            continue;
        }
        const GiVolumeData data = giData(*volume, *node);
        if (contains(data, camera)) {
            return data;
        }
        if (!first) {
            first = data;
        }
    }

    return first;
}

} // namespace yqlora
