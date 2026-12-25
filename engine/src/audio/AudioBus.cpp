#include "yqlora/audio/AudioBus.hpp"

#include <set>

namespace yqlora {

std::vector<AudioBus> defaultAudioBuses()
{
    const auto child = [](std::string_view name, bool pausedWithGame) {
        AudioBus bus;
        bus.name = std::string(name);
        bus.parent = std::string(kMasterBus);
        bus.pausedWithGame = pausedWithGame;

        return bus;
    };
    AudioBus master;
    master.name = std::string(kMasterBus);
    AudioEffect limiter;
    limiter.type = AudioEffectType::Limiter;
    master.effects.push_back(limiter);

    return {
        master,
        child(kMusicBus, true),
        child(kEffectsBus, true),
        child(kVoiceBus, true),
        child(kInterfaceBus, false),
    };
}

std::string audioBusParent(const AudioBus& bus, const std::function<const AudioBus*(std::string_view)>& find)
{
    if (bus.name == kMasterBus) {
        return {};
    }
    const AudioBus* parent = find(bus.parent);
    std::set<std::string_view> visited{bus.name};
    for (const AudioBus* step = parent; step && step->name != kMasterBus; step = find(step->parent)) {
        if (!visited.insert(step->name).second) {
            parent = nullptr;
            break;
        }
    }

    return parent ? parent->name : std::string(kMasterBus);
}

} // namespace yqlora
