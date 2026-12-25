#pragma once

#include "yqlora/core/Export.hpp"

#include <memory>

struct ma_engine;

namespace yqlora {

class AudioClipReader;
struct AudioClipData;

// Одно воспроизведение звука: ma_sound над своим AudioClipReader. Звучит,
// пока играет и его ничто не держит: ни своя пауза, ни пауза игры, ни
// лимит голосов (виртуальный голос идёт молча по часам и возвращается с
// того места, где был бы). Пространство считает тот, кто им владеет
// (spatialize), голос только применяет громкость, панораму и высоту.
// Только главный поток.
class YQLORA_API AudioVoice {
public:
    AudioVoice(ma_engine& engine, std::shared_ptr<const AudioClipData> clip);
    ~AudioVoice();

    AudioVoice(const AudioVoice&) = delete;
    AudioVoice& operator=(const AudioVoice&) = delete;

    // Звук открылся: у пустого или битого клипа - нет.
    bool valid() const
    {
        return m_ready;
    }

    void setLooping(bool loop);

    // Громкость (уже с расстоянием и конусом), панорама и высота этого кадра.
    void apply(float volume, float pan, float pitch);

    // С начала.
    void play();
    void stop();
    // Пауза самого звука (pause, resume).
    void setPaused(bool paused);
    // Пауза снаружи: игра на паузе.
    void setHeld(bool held);
    void setVirtual(bool isVirtual);

    // Виртуальный голос двигает свои часы на seconds времени игры.
    void advance(float seconds);

    // Конец кадра: дошёл ли звук до конца (без повтора). true - один раз,
    // в кадр, когда закончился; после этого голос остановлен.
    bool takeFinished();

    // Играет: запущен и не закончился, пусть даже на паузе или виртуальный.
    bool playing() const
    {
        return m_playing;
    }

    bool paused() const
    {
        return m_paused;
    }

    bool isVirtual() const
    {
        return m_virtual;
    }

    // Громкость последнего apply: по ней лимит выбирает тихие.
    float loudness() const
    {
        return m_volume;
    }

    // Где звук сейчас, секунды от начала клипа.
    double time() const;
    void seek(double seconds);

    double length() const;

private:
    // Звучит ли ma_sound: запускает или останавливает его по состоянию.
    void sync();
    bool audible() const;

    std::shared_ptr<const AudioClipData> m_clip;
    std::unique_ptr<AudioClipReader> m_reader;
    struct Sound;
    std::unique_ptr<Sound> m_sound;
    bool m_ready = false;
    bool m_loop = false;
    bool m_playing = false;
    bool m_paused = false;
    bool m_held = false;
    bool m_virtual = false;
    // play начинает доигравший звук сначала: miniaudio иначе считает его законченным.
    bool m_restart = false;
    float m_volume = 1.0f;
    float m_pitch = 1.0f;
    // Часы виртуального голоса, секунды клипа.
    double m_virtualTime = 0.0;
};

} // namespace yqlora
