#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct ma_engine;
struct ma_sound;

namespace yqlora {

// Шины в графе miniaudio: у каждой своя группа звуков (ma_sound_group) и
// цепочка узлов эффектов до шины-родителя, у Master - до выхода. Один на
// звуковой движок. apply ставит шины по описанию: те же имена остаются теми
// же группами (звуки в них не прерываются), новые создаются, ушедшие
// убираются, параметры эффектов меняются на ходу, а цепочка строится
// заново, только если в ней другие эффекты. Только главный поток.
class YQLORA_API AudioMixer {
public:
    explicit AudioMixer(ma_engine& engine);
    ~AudioMixer();

    AudioMixer(const AudioMixer&) = delete;
    AudioMixer& operator=(const AudioMixer&) = delete;

    // Громкость и mute здесь - уже итоговые (с выбором игрока и с тем, что
    // поменял код). Без Master в списке он добавляется: громкость 1, без
    // эффектов. Повтор имени - в счёт идёт первая шина.
    void apply(const std::vector<AudioBus>& buses);

    // Группа шины bus (ma_sound_group*); нет такой - Master.
    ma_sound* group(std::string_view bus) const;

    // Стоит ли шина bus на паузе игры; нет такой - как Master.
    bool pausedWithGame(std::string_view bus) const;

    // Растёт, когда группы создаются или убираются: звук, который помнит
    // свою группу, по нему знает, что пора подключиться заново.
    std::uint64_t revision() const
    {
        return m_revision;
    }

private:
    struct Bus;

    Bus* find(std::string_view name) const;
    void wire();

    ma_engine& m_engine;
    std::map<std::string, std::unique_ptr<Bus>, std::less<>> m_buses;
    std::vector<AudioBus> m_applied;
    bool m_hasApplied = false;
    std::uint64_t m_revision = 0;
};

} // namespace yqlora
