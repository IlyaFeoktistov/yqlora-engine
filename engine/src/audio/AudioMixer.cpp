#include "yqlora/audio/AudioMixer.hpp"

#include "yqlora/audio/AudioEffectNode.hpp"
#include "yqlora/core/Log.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <set>

namespace yqlora {

struct AudioMixer::Bus {
    AudioBus desc;
    ma_sound_group group{};
    bool ready = false;
    // По одному на эффект описания, в том же порядке; nullptr - не создался.
    std::vector<std::unique_ptr<AudioEffectNode>> effects;

    Bus() = default;
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;

    ~Bus()
    {
        // Сначала группа: она отцепляется от цепочки, потом уходят узлы.
        if (ready) {
            ma_sound_group_uninit(&group);
        }
        effects.clear();
    }
};

namespace {

bool sameKinds(const std::vector<AudioEffect>& a, const std::vector<AudioEffect>& b)
{
    return std::ranges::equal(a, b, [](const AudioEffect& x, const AudioEffect& y) {
        return x.type == y.type;
    });
}

} // namespace

AudioMixer::AudioMixer(ma_engine& engine)
    : m_engine(engine)
{
}

AudioMixer::~AudioMixer() = default;

AudioMixer::Bus* AudioMixer::find(std::string_view name) const
{
    const auto found = m_buses.find(name);

    return found != m_buses.end() ? found->second.get() : nullptr;
}

ma_sound* AudioMixer::group(std::string_view bus) const
{
    Bus* found = find(bus);
    if (!found) {
        found = find(kMasterBus);
    }

    return found && found->ready ? &found->group : nullptr;
}

bool AudioMixer::pausedWithGame(std::string_view bus) const
{
    const Bus* found = find(bus);
    if (!found) {
        found = find(kMasterBus);
    }

    return !found || found->desc.pausedWithGame;
}

void AudioMixer::apply(const std::vector<AudioBus>& buses)
{
    if (m_hasApplied && buses == m_applied) {
        return;
    }
    m_applied = buses;
    m_hasApplied = true;

    std::vector<const AudioBus*> wanted;
    std::set<std::string_view> names;
    for (const AudioBus& bus : buses) {
        if (!bus.name.empty() && names.insert(bus.name).second) {
            wanted.push_back(&bus);
        }
    }
    AudioBus defaultMaster;
    defaultMaster.name = std::string(kMasterBus);
    if (!names.contains(kMasterBus)) {
        wanted.push_back(&defaultMaster);
    }

    for (auto it = m_buses.begin(); it != m_buses.end();) {
        if (std::ranges::none_of(wanted, [&](const AudioBus* bus) {
                return bus->name == it->first;
            })) {
            it = m_buses.erase(it);
            ++m_revision;
        } else {
            ++it;
        }
    }

    for (const AudioBus* desc : wanted) {
        auto& slot = m_buses[desc->name];
        if (!slot) {
            slot = std::make_unique<Bus>();
            // Высота и пространство у шины не меняются: без них группа не
            // держит в себе задержку ресемплера.
            const ma_uint32 flags = MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION;
            slot->ready = ma_sound_group_init(&m_engine, flags, nullptr, &slot->group) == MA_SUCCESS;
            if (!slot->ready) {
                log::error("Audio bus '{}' is not created", desc->name);
            }
            ++m_revision;
        }
        Bus& bus = *slot;
        const bool keepNodes = sameKinds(bus.desc.effects, desc->effects) && bus.effects.size() == desc->effects.size()
                               && std::ranges::all_of(bus.effects, [](const auto& node) {
                                      return node != nullptr;
                                  });
        bool updated = keepNodes;
        for (std::size_t i = 0; updated && i < desc->effects.size(); ++i) {
            updated = bus.effects[i]->update(desc->effects[i]);
        }
        if (!updated) {
            // Группа отцепляется от старой цепочки при перецепке ниже; узлы
            // уходят, только когда на них ничего не смотрит.
            if (bus.ready) {
                ma_node_detach_output_bus(&bus.group, 0);
            }
            bus.effects.clear();
            for (const AudioEffect& effect : desc->effects) {
                bus.effects.push_back(makeAudioEffectNode(m_engine, effect));
            }
        }
        bus.desc = *desc;
        if (bus.ready) {
            ma_sound_group_set_volume(&bus.group, bus.desc.mute ? 0.0f : std::clamp(bus.desc.volume, 0.0f, 1.0f));
        }
    }
    wire();
}

void AudioMixer::wire()
{
    // Родитель шины: по цепочке родителей не встречая её же; пусто, нет
    // такой или по кругу - Master, а у Master - выход движка.
    const auto parentOf = [&](const Bus& bus) -> void* {
        if (bus.desc.name == kMasterBus) {
            return ma_engine_get_endpoint(&m_engine);
        }
        Bus* parent = find(bus.desc.parent);
        std::set<const Bus*> visited{&bus};
        for (const Bus* step = parent; step && step->desc.name != kMasterBus; step = find(step->desc.parent)) {
            if (!visited.insert(step).second) {
                parent = nullptr;
                break;
            }
        }
        if (!parent || !parent->ready) {
            parent = find(kMasterBus);
        }

        return parent && parent->ready ? static_cast<void*>(&parent->group) : ma_engine_get_endpoint(&m_engine);
    };
    for (const auto& [name, bus] : m_buses) {
        if (!bus->ready) {
            continue;
        }
        void* previous = &bus->group;
        for (std::size_t i = 0; i < bus->effects.size(); ++i) {
            AudioEffectNode* node = bus->effects[i].get();
            if (!node) {
                continue;
            }
            if (!bus->desc.effects[i].enabled) {
                ma_node_detach_output_bus(node->node(), 0);
                continue;
            }
            ma_node_attach_output_bus(previous, 0, node->node(), 0);
            previous = node->node();
        }
        ma_node_attach_output_bus(previous, 0, parentOf(*bus), 0);
    }
}

} // namespace yqlora
