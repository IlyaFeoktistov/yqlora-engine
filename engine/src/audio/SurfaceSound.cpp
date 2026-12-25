#include "yqlora/audio/SurfaceSound.hpp"

#include "yqlora/physics/PhysicsSettings.hpp"

#include <algorithm>

namespace yqlora {

const std::vector<Ref<AudioClipAsset>>& clipsForSurface(
    const std::vector<SurfaceSound>& surfaces,
    const std::vector<Ref<AudioClipAsset>>& fallback,
    ResourceId material,
    const PhysicsSettings& settings
)
{
    const auto found = std::ranges::find_if(surfaces, [&](const SurfaceSound& surface) {
        return settings.materialFor(surface.material) == material;
    });

    return found != surfaces.end() ? found->clips : fallback;
}

ClipChooser::ClipChooser(std::uint64_t seed)
    : m_random(seed)
{
}

Ref<AudioClipAsset> ClipChooser::pick(const std::vector<Ref<AudioClipAsset>>& clips)
{
    if (clips.empty()) {
        return {};
    }
    std::size_t index = m_random.next() % clips.size();
    // Тот же, что в прошлый раз, - сдвиг на 1..n-1 по кругу: равномерно
    // среди остальных и без повторных бросков.
    if (clips.size() > 1 && clips[index].id == m_last) {
        index = (index + 1 + m_random.next() % (clips.size() - 1)) % clips.size();
    }
    m_last = clips[index].id;

    return clips[index];
}

float ClipChooser::range(float min, float max)
{
    return m_random.range(min, max);
}

} // namespace yqlora
