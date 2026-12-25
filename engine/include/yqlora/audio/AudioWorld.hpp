#pragma once

#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <memory>
#include <vector>

namespace yqlora {

class AudioListener;
class AudioSource;

// Звук сцены: её источники, слушатель и разовые звуки. Звучит только идущая
// игра - копия Play и собранная игра; редактируемая сцена молчит, даже если
// в ней есть источники. В lateUpdate, после onLateUpdate скриптов (узлы уже
// на местах), ставит каждому звуку громкость, панораму и высоту по
// слушателю, держит лимит голосов (AudioSettings::maxVoices) и зовёт
// onFinished. Игра на паузе (шкала времени 0) - звуки стоят.
class YQLORA_API AudioWorld final : public SceneSystem {
public:
    YQLORA_TYPE(AudioWorld, SceneSystem)

    explicit AudioWorld(Scene& scene);
    ~AudioWorld() override;

    void lateUpdate(float deltaSeconds) override;

    // Сцена сейчас может звучать.
    bool audible() const;

    // Разовый звук в точке position (выстрел, шаг): без компонента, живёт,
    // пока не доиграет. false - сцена не звучит или клипа нет.
    bool playOneShot(
        Ref<AudioClipAsset> clip,
        const Vec3& position,
        float volume = 1.0f,
        const SpatialSound& spatial = {}
    );

    // Разовых звуков, которые ещё играют.
    std::size_t oneShotCount() const;

    // Откуда слышно в этот кадр.
    Vec3 listenerPosition() const;

    void add(AudioSource& source);
    void remove(const AudioSource& source);
    void add(AudioListener& listener);
    void remove(const AudioListener& listener);

    // Сразу поставить звуку источника громкость, панораму и высоту по
    // нынешнему слушателю: только что начатый звук не звучит ни мгновения
    // без них.
    void place(AudioSource& source);

private:
    void updateEar(float deltaSeconds);
    void limitVoices();
    bool held() const;

    struct State;
    std::unique_ptr<State> m_state;
    std::vector<AudioSource*> m_sources;
    std::vector<AudioListener*> m_listeners;
};

} // namespace yqlora
