#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Noise.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <optional>

namespace yqlora {

class Scene;

// Шум из ресурса .ynoise в ресурсах сцены scene; nullopt, если ресурса нет
// или он не прочитался. Берите заново после правки файла: шум не следит за
// ним сам.
YQLORA_API std::optional<Noise> loadNoise(const Scene& scene, Ref<NoiseAsset> noise);

} // namespace yqlora
