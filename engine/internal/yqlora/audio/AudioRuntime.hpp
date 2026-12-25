#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <memory>
#include <span>

struct ma_engine;

namespace yqlora {

class Acoustics;
class AudioMixer;

// Частота и число каналов звука движка: стерео 48 кГц, как у большинства
// устройств, поэтому пересчёт частоты почти никогда не нужен.
inline constexpr std::uint32_t kAudioSampleRate = 48000;
inline constexpr std::uint32_t kAudioChannels = 2;

// Куда идёт звук: на устройство вывода по умолчанию или никуда - тогда его
// кадры читает тот, кто проверяет (тесты, запуск без окна).
enum class AudioOutput : std::uint8_t {
    None,
    Device,
};

// Звуковой движок miniaudio, один на программу: общий для редактора и
// копии Play, как среда физики. Создаётся при первом обращении, поэтому
// службы без звука ничего не платят. Не найдено устройство - звук идёт
// никуда, с одним сообщением в лог. Только главный поток.
class YQLORA_API AudioRuntime {
public:
    AudioRuntime();
    ~AudioRuntime();

    AudioRuntime(const AudioRuntime&) = delete;
    AudioRuntime& operator=(const AudioRuntime&) = delete;

    // До запуска: куда идёт звук. По умолчанию None, устройство включает
    // приложение (игра и редактор).
    void setOutput(AudioOutput output);

    // Запускает движок, если ещё нет.
    void start();

    bool started() const
    {
        return m_state != nullptr;
    }

    // Куда звук идёт на деле: Device, если устройство открылось.
    AudioOutput output() const;

    // Только без устройства: следующие кадры звука в out, по kAudioChannels
    // чисел на кадр (размер out кратен им).
    void read(std::span<float> out);

    // Без звука совсем (кнопка редактора для Play); громкости шин не меняются.
    void setMuted(bool muted);

    bool muted() const
    {
        return m_muted;
    }

    // Весь звук стоит на месте и потом идёт дальше с того же места (Pause
    // редактора во время Play); без устройства read отдаёт тишину, не
    // двигая звуки.
    void setPaused(bool paused);

    bool paused() const
    {
        return m_paused;
    }

    ma_engine& engine();

    // Шины движка (запускает его, если ещё нет).
    AudioMixer& mixer();

    // Steam Audio движка (запускает его, если ещё нет).
    const Acoustics& acoustics();

private:
    struct State;

    std::unique_ptr<State> m_state;
    AudioOutput m_wanted = AudioOutput::None;
    bool m_muted = false;
    bool m_paused = false;
};

} // namespace yqlora
