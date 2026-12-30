#include "yqlora/math/NoiseResource.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Scene.hpp"

namespace yqlora {

std::optional<Noise> loadNoise(const Scene& scene, Ref<NoiseAsset> noise)
{
    const auto data = scene.services().resources().get<NoiseData>(noise.id);
    if (!data) {
        return std::nullopt;
    }

    return Noise(data.data->settings);
}

} // namespace yqlora
