#include "yqlora/audio/AmbientZone.hpp"

#include "yqlora/audio/AudioWorld.hpp"

#include <algorithm>
#include <numeric>

namespace yqlora {

void AmbientZone::onEnterScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->add(*this);
    }
}

void AmbientZone::onExitScene()
{
    if (AudioWorld* world = audioWorldOf(*this)) {
        world->remove(*this);
    }
}

std::vector<float> blendAmbientZones(const std::vector<AmbientZoneSample>& zones)
{
    std::vector<std::size_t> order(zones.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::ranges::stable_sort(order, [&](std::size_t a, std::size_t b) {
        return zones[a].priority > zones[b].priority;
    });
    std::vector<float> shares(zones.size(), 0.0f);
    float open = 1.0f;
    for (std::size_t first = 0; first < order.size();) {
        const int priority = zones[order[first]].priority;
        float heaviest = 0.0f;
        std::size_t next = first;
        for (; next < order.size() && zones[order[next]].priority == priority; ++next) {
            const float weight = std::clamp(zones[order[next]].weight, 0.0f, 1.0f);
            shares[order[next]] = weight * open;
            heaviest = std::max(heaviest, weight);
        }
        open *= 1.0f - heaviest;
        first = next;
    }

    return shares;
}

} // namespace yqlora
