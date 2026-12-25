#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <memory>
#include <string>

namespace yqlora {

class AudioVoice;
struct AcousticPath;
struct AudioListenerFrame;

inline constexpr int kDefaultAudioPriority = 128;
inline constexpr int kMaxAudioPriority = 255;

// Звук на узле: клип, громкость, высота, повтор и как он звучит в
// пространстве (SpatialSound). Положение, взгляд и скорость - от узла
// каждый кадр, после onLateUpdate скриптов (AudioWorld). Звучит только
// идущая игра: в редактируемой сцене play ничего не делает.
class YQLORA_API AudioSource final : public Component {
public:
    YQLORA_TYPE(AudioSource, Component)

    AudioSource();
    ~AudioSource() override;

    Ref<AudioClipAsset> clip() const
    {
        return m_clip;
    }

    // Новый клип со следующего play.
    void setClip(Ref<AudioClipAsset> clip)
    {
        m_clip = clip;
    }

    // 0..1.
    float volume() const
    {
        return m_volume;
    }

    void setVolume(float volume);

    // Множитель высоты и скорости: 2 - на октаву выше и вдвое короче.
    float pitch() const
    {
        return m_pitch;
    }

    void setPitch(float pitch);

    bool loop() const
    {
        return m_loop;
    }

    void setLoop(bool loop);

    bool playOnStart() const
    {
        return m_playOnStart;
    }

    void setPlayOnStart(bool play)
    {
        m_playOnStart = play;
    }

    // Шина, в которую идёт звук (раздел Audio); нет такой - Master.
    const std::string& bus() const
    {
        return m_bus;
    }

    void setBus(std::string bus);

    // Важность при лимите голосов: больше - важнее, 0..255. Сверх лимита
    // виртуальными становятся менее важные, а среди равных - тихие.
    int priority() const
    {
        return m_priority;
    }

    void setPriority(int priority);

    const SpatialSound& spatialSound() const
    {
        return m_spatial;
    }

    // Значения прижимаются (clamped).
    void setSpatialSound(const SpatialSound& spatial);

    // С начала; играющий начинается заново.
    void play();
    void stop();
    void pause();
    void resume();
    // Играет: начат и не закончился, пусть даже на паузе.
    bool isPlaying() const;
    bool isPaused() const;
    // Секунды от начала клипа.
    float time() const;
    void seek(float seconds);

    // Звук дошёл до конца (без повтора); stop не считается.
    Event<> onFinished;

    // Для AudioWorld: пространство этого кадра для слушателя frame и путь
    // через стены path, пауза игры held, шаг виртуальных часов. Без голоса
    // ничего не делает.
    void updateVoice(const AudioListenerFrame& frame, const AcousticPath& path, float deltaSeconds, bool held);
    // Голос, если звук играет; иначе nullptr.
    AudioVoice* voice() const;
    // Конец кадра: onFinished, если звук закончился.
    void finishFrame();

protected:
    void onStart() override;
    void onEnterScene() override;
    void onExitScene() override;
    void onDisable() override;

private:
    Ref<AudioClipAsset> m_clip;
    float m_volume = 1.0f;
    float m_pitch = 1.0f;
    bool m_loop = false;
    bool m_playOnStart = true;
    int m_priority = kDefaultAudioPriority;
    std::string m_bus = std::string(kEffectsBus);
    SpatialSound m_spatial;

    std::unique_ptr<AudioVoice> m_voice;
    // Где узел был прошлый кадр: скорость для допплера.
    Vec3 m_lastPosition{0.0f};
    bool m_hasLastPosition = false;
};

} // namespace yqlora
