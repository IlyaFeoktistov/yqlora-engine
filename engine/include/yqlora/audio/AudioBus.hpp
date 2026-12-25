#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Шины по умолчанию. Master - корень: всё приходит в него, он - на выход.
inline constexpr std::string_view kMasterBus = "Master";
inline constexpr std::string_view kMusicBus = "Music";
inline constexpr std::string_view kEffectsBus = "Effects";
inline constexpr std::string_view kVoiceBus = "Voice";
inline constexpr std::string_view kInterfaceBus = "Interface";

enum class AudioEffectType : std::uint8_t {
    // Срезает высокие частоты выше cutoff: звук под водой, за дверью.
    LowPass,
    // Срезает низкие ниже cutoff: рация, телефон.
    HighPass,
    // Повтор через delay секунд, каждый тише на feedback: эхо в горах.
    Delay,
    // Отзвук помещения: roomSize, damping, width, wet.
    Reverb,
    // Не пускает громкость выше ceiling: сумма многих звуков не хрипит.
    Limiter,
};

inline constexpr float kDefaultCutoff = 1000.0f;
inline constexpr float kMinCutoff = 10.0f;
inline constexpr float kMaxCutoff = 20000.0f;
inline constexpr float kDefaultEchoDelay = 0.3f;
inline constexpr float kMaxEchoDelay = 5.0f;
inline constexpr float kDefaultFeedback = 0.4f;
inline constexpr float kDefaultWet = 0.3f;
inline constexpr float kDefaultRoomSize = 0.5f;
inline constexpr float kDefaultDamping = 0.25f;
inline constexpr float kDefaultCeiling = 0.98f;
inline constexpr float kDefaultRelease = 0.1f;

// Эффект в цепочке шины. Поля, которые типу не нужны, он не читает.
struct AudioEffect {
    AudioEffectType type = AudioEffectType::LowPass;
    bool enabled = true;
    // LowPass, HighPass: частота среза, Гц.
    float cutoff = kDefaultCutoff;
    // Delay: задержка повтора, секунды, и доля громкости каждого следующего.
    float delay = kDefaultEchoDelay;
    float feedback = kDefaultFeedback;
    // Delay, Reverb: доля обработанного звука поверх исходного, 0..1.
    float wet = kDefaultWet;
    // Reverb: размер помещения и как быстро гаснут высокие, 0..1; ширина
    // стерео, 0..1.
    float roomSize = kDefaultRoomSize;
    float damping = kDefaultDamping;
    float width = 1.0f;
    // Limiter: потолок громкости, 0..1, и за сколько секунд громкость
    // возвращается после пика.
    float ceiling = kDefaultCeiling;
    float release = kDefaultRelease;

    bool operator==(const AudioEffect&) const = default;
};

// Шина: куда сходятся звуки одного рода (музыка, эффекты, интерфейс), со
// своей громкостью и цепочкой эффектов. Выход шины - в шину parent; пусто,
// нет такой или по кругу - в Master.
struct AudioBus {
    std::string name;
    std::string parent;
    // 0..1.
    float volume = 1.0f;
    bool mute = false;
    // Стоит, пока игра на паузе (шкала времени 0): звуки игры да, звуки
    // меню нет.
    bool pausedWithGame = true;
    std::vector<AudioEffect> effects;

    bool operator==(const AudioBus&) const = default;
};

// Master с лимитером и под ним Music, Effects, Voice, Interface (не стоит на паузе).
YQLORA_API std::vector<AudioBus> defaultAudioBuses();

// Куда идёт выход шины bus: её parent, если такая шина есть и цепочка
// родителей не замыкается; иначе Master. У самого Master - пусто: он идёт
// на выход. find - шина по имени, nullptr - такой нет.
YQLORA_API std::string audioBusParent(
    const AudioBus& bus,
    const std::function<const AudioBus*(std::string_view)>& find
);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AudioEffectType, "LowPass", "HighPass", "Delay", "Reverb", "Limiter")

YQLORA_RECORD(
    yqlora::AudioEffect,
    field("type", &yqlora::AudioEffect::type),
    field("enabled", &yqlora::AudioEffect::enabled),
    field("cutoff", &yqlora::AudioEffect::cutoff)
        .range(yqlora::kMinCutoff, yqlora::kMaxCutoff)
        .shownWhen("type", {"LowPass", "HighPass"}),
    field("delay", &yqlora::AudioEffect::delay).range(0.0f, yqlora::kMaxEchoDelay).shownWhen("type", {"Delay"}),
    field("feedback", &yqlora::AudioEffect::feedback).range(0.0f, 1.0f).shownWhen("type", {"Delay"}),
    field("wet", &yqlora::AudioEffect::wet).range(0.0f, 1.0f).shownWhen("type", {"Delay", "Reverb"}),
    field("roomSize", &yqlora::AudioEffect::roomSize).range(0.0f, 1.0f).shownWhen("type", {"Reverb"}),
    field("damping", &yqlora::AudioEffect::damping).range(0.0f, 1.0f).shownWhen("type", {"Reverb"}),
    field("width", &yqlora::AudioEffect::width).range(0.0f, 1.0f).shownWhen("type", {"Reverb"}),
    field("ceiling", &yqlora::AudioEffect::ceiling).range(0.0f, 1.0f).shownWhen("type", {"Limiter"}),
    field("release", &yqlora::AudioEffect::release).range(0.0f, 1.0f).shownWhen("type", {"Limiter"})
)

YQLORA_RECORD(
    yqlora::AudioBus,
    field("name", &yqlora::AudioBus::name),
    field("parent", &yqlora::AudioBus::parent, PropertyHint::AudioBusName),
    field("volume", &yqlora::AudioBus::volume, PropertyHint::Volume).range(0.0f, 1.0f),
    field("mute", &yqlora::AudioBus::mute),
    field("pausedWithGame", &yqlora::AudioBus::pausedWithGame),
    field("effects", &yqlora::AudioBus::effects)
)
