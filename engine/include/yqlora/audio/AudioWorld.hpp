#pragma once

#include "yqlora/audio/AudioBus.hpp"
#include "yqlora/audio/ReverbZone.hpp"
#include "yqlora/audio/SpatialSound.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class AmbientZone;
class AudioListener;
class AudioSource;
class Component;
class AudioVoice;
class AcousticProbes;
struct AcousticPath;
struct AcousticProbeData;

// Звук сцены: её источники, слушатель, разовые звуки и шины. Звучит только
// идущая игра - копия Play и собранная игра; редактируемая сцена молчит,
// даже если в ней есть источники. В lateUpdate, после onLateUpdate скриптов
// (узлы уже на местах), ставит шины по разделу Audio (с громкостями игрока
// и тем, что поменял код), каждому звуку - громкость, панораму и высоту по
// слушателю, держит лимит голосов (AudioSettings::maxVoices) и зовёт
// onFinished. Игра на паузе (шкала времени 0) - стоят звуки шин с
// pausedWithGame, звуки меню идут.
class YQLORA_API AudioWorld final : public SceneSystem {
public:
    YQLORA_TYPE(AudioWorld, SceneSystem)

    explicit AudioWorld(Scene& scene);
    ~AudioWorld() override;

    void lateUpdate(float deltaSeconds) override;

    // Сцена сейчас может звучать.
    bool audible() const;

    // Разовый звук в точке position (выстрел, шаг) в шине bus: без
    // компонента, живёт, пока не доиграет. false - сцена не звучит или
    // клипа нет. pitch - высота и скорость, как у источника.
    bool playOneShot(
        Ref<AudioClipAsset> clip,
        const Vec3& position,
        std::string_view bus = kEffectsBus,
        float volume = 1.0f,
        const SpatialSound& spatial = {},
        float pitch = 1.0f
    );

    // Разовых звуков, которые ещё играют.
    std::size_t oneShotCount() const;

    // Откуда слышно в этот кадр.
    Vec3 listenerPosition() const;

    // Громкость шины, которую выбрал игрок (меню настроек): хранится в его
    // настройках, см. AudioChoice. busVolume - что действует: выбор игрока,
    // а без него - раздел Audio.
    void setBusVolume(std::string_view bus, float volume);
    float busVolume(std::string_view bus) const;

    // Шина без звука до конца сцены поверх раздела Audio (не хранится).
    void setBusMuted(std::string_view bus, bool muted);
    bool busMuted(std::string_view bus) const;

    // Эффект index шины bus до конца сцены поверх раздела Audio: фильтр под
    // водой, отзвук в пещере. false - у шины нет такого эффекта.
    bool setBusEffect(std::string_view bus, std::size_t index, const AudioEffect& effect);
    std::optional<AudioEffect> busEffect(std::string_view bus, std::size_t index) const;

    void add(AudioSource& source);
    void remove(const AudioSource& source);
    void add(AudioListener& listener);
    void remove(const AudioListener& listener);
    void add(ReverbZone& zone);
    void remove(const ReverbZone& zone);

    void add(AcousticProbes& probes);
    void remove(const AcousticProbes& probes);

    // Отзвук сейчас берётся из запечённых проб (слушатель в коробке
    // AcousticProbes с данными), а не считается на ходу.
    bool reverbBaked() const;

    void add(AmbientZone& zone);
    void remove(const AmbientZone& zone);

    // Громкость фона зоны zone, которая звучит сейчас (с её volume, краем
    // формы, закрытием старшими зонами и плавным переходом).
    float ambientVolume(const AmbientZone& zone) const;

    // Звучание зон отзвука в точке слушателя в этот кадр (kNoReverbZone -
    // зон там нет).
    const ReverbPreset& zoneReverb() const;

    // Голос клипа clip в шине bus, ещё не начатый; nullptr - сцена не
    // звучит, клипа нет или он не открылся.
    std::unique_ptr<AudioVoice> makeVoice(Ref<AudioClipAsset> clip, std::string_view bus);

    // Сколько лучей стен ушло в прошлом кадре (не больше
    // AudioSettings::acousticRaysPerFrame).
    int raysLastFrame() const;

    // Путь голоса voice через стены, как его сейчас слышно; открытый, если
    // его ещё не считали.
    const AcousticPath& pathOf(const AudioVoice* voice) const;

    // Посчитать отзвук по геометрии вокруг слушателя сейчас, в этом потоке,
    // не дожидаясь расчёта в фоне (тесты, загрузка уровня).
    void simulateReflectionsNow();

    // Сразу поставить звуку источника громкость, панораму и высоту по
    // нынешнему слушателю: только что начатый звук не звучит ни мгновения
    // без них.
    void place(AudioSource& source);

private:
    // Звук, которому нужен путь до слушателя в этот кадр.
    struct PathCandidate;

    // То, что код поменял в шине до конца сцены.
    struct BusOverride {
        std::optional<bool> muted;
        std::map<std::size_t, AudioEffect> effects;
    };

    void updateEar(float deltaSeconds);
    // Первый включённый слушатель на Node3D; nullptr - его нет.
    const AudioListener* activeListener() const;
    // Узел, откуда слушатель слышит: hearFrom или свой.
    const Node3D* hearingNode(const AudioListener& listener) const;
    // Пути звуков через стены в пределах бюджета лучей и их сглаживание.
    void tracePaths(float deltaSeconds);
    // Обход препятствий по пробам: источник путей на каждый звук в мире.
    void traceAround(const std::vector<PathCandidate>& candidates);
    // Отзвук: создать узел (и расчёт по геометрии, если он включён), отдать
    // геометрию и слушателя, забрать отклик, смешать зоны.
    void ensureReverb();
    // immediately - геометрия мира сейчас же, без паузы между перестройками.
    void updateReverb(bool immediately = false);
    // Запечённые пробы, в коробке которых слушатель; nullptr - их нет.
    std::shared_ptr<const AcousticProbeData> probesAtListener() const;
    ReverbPreset blendZones() const;
    // Фон: громкости зон в точке слушателя, их голоса.
    void updateAmbience(float deltaSeconds);
    // Выход отзвука - в группу master (ma_sound_group*).
    void attachReverbOutput(void* master);
    void applyBuses();
    std::vector<AudioBus> effectiveBuses() const;
    void limitVoices();
    bool held() const;
    // Стоит ли звук шины bus сейчас: игра на паузе, а шина стоит вместе с ней.
    bool heldBus(std::string_view bus) const;

    struct State;
    std::unique_ptr<State> m_state;
    std::vector<AudioSource*> m_sources;
    std::vector<AudioListener*> m_listeners;
    std::vector<ReverbZone*> m_zones;
    std::vector<AmbientZone*> m_ambientZones;
    std::vector<AcousticProbes*> m_probes;
    std::map<std::string, BusOverride, std::less<>> m_overrides;
};

// Звук сцены, в которой узел компонента component; nullptr - не в сцене.
YQLORA_API AudioWorld* audioWorldOf(const Component& component);

} // namespace yqlora
