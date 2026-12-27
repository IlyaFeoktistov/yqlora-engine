#include "yqlora/render/FrameExtract.hpp"

#include "yqlora/render/FogVolume.hpp"
#include "yqlora/render/PostProcessSystem.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <algorithm>

namespace yqlora {

std::vector<FogVolumeData> extractFogVolumes(const PostProcessSystem& system, float time)
{
    std::vector<FogVolumeData> volumes;
    for (const FogVolume* volume : system.fogVolumes()) {
        const auto* node = dynamic_cast<const Node3D*>(volume->owner());
        if (!node || !volume->enabled() || !node->activeInHierarchy() || volume->density <= 0.0f) {
            continue;
        }
        if (volumes.size() == kMaxFogVolumes) {
            break;
        }
        const Mat4 world = node->worldMatrix();
        volumes.push_back({
            .worldToLocal = glm::inverse(world),
            .localToWorld = world,
            .shape = volume->shape,
            .density = std::min(volume->density, kMaxFogDensity),
            .albedo = math::srgbToLinear(glm::clamp(volume->albedo, Vec3(0.0f), Vec3(1.0f))),
            .noiseScale = std::max(volume->noiseScale, kMinFogNoiseScale),
            .noiseStrength = std::clamp(volume->noiseStrength, 0.0f, 1.0f),
            .noiseOffset = volume->wind * time,
        });
    }

    return volumes;
}

} // namespace yqlora
