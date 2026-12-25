#include "yqlora/audio/AudioBus.hpp"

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

} // namespace yqlora
