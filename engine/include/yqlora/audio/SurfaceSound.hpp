#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Random.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace yqlora {

class PhysicsSettings;

// Клипы, которые слышны на поверхности из физического материала material:
// шаг по камню, удар ящика о дерево. Пустой material - материал по
// умолчанию раздела Physics.
struct SurfaceSound {
    Ref<PhysicsMaterialData> material;
    std::vector<Ref<AudioClipAsset>> clips;

    bool operator==(const SurfaceSound&) const = default;
};

// Клипы поверхности из материала material (colliderMaterial): из первой
// записи surfaces с ним, а без такой записи - fallback.
YQLORA_API const std::vector<Ref<AudioClipAsset>>& clipsForSurface(
    const std::vector<SurfaceSound>& surfaces,
    const std::vector<Ref<AudioClipAsset>>& fallback,
    ResourceId material,
    const PhysicsSettings& settings
);

// Случайный клип из списка, один и тот же не дважды подряд (если в списке
// больше одного): ряд одинаковых шагов слух сразу замечает.
class YQLORA_API ClipChooser {
public:
    explicit ClipChooser(std::uint64_t seed = 0);

    // Пустой Ref - список пуст.
    Ref<AudioClipAsset> pick(const std::vector<Ref<AudioClipAsset>>& clips);

    // Случайное число [min, max) того же генератора: разброс высоты звука.
    float range(float min, float max);

private:
    Random m_random;
    ResourceId m_last = 0;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::SurfaceSound,
    field("material", &yqlora::SurfaceSound::material),
    field("clips", &yqlora::SurfaceSound::clips)
)
