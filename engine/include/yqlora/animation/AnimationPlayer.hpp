#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/animation/AnimationBinding.hpp"
#include "yqlora/animation/AnimationPose.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class EngineServices;

// Слой проигрывателя поверх основного: своя анимация на ветках mask (узлы
// и всё под ними; пусто - всё дерево), с весом weight, заменой или
// прибавкой (blend). Машет рукой, пока ноги бегут: слой Wave с маской
// плеча. Слои по порядку, каждый поверх предыдущих.
struct AnimationLayer {
    std::string name;
    float weight = 1.0f;
    AnimationBlend blend = AnimationBlend::Override;
    std::vector<NodeRef> mask{};
    // Играет на слое с начала игры (onStart); пусто - слой ждёт playLayer.
    Ref<AnimationData> animation{};

    bool operator==(const AnimationLayer&) const = default;
};

// Проигрывает анимации (.yanim) на дереве от узла root (пусто - свой узел):
// основную анимацию и слои поверх неё, с плавными переходами. Время идёт в
// systems.update, после onUpdate скриптов (AnimationSystem): скрипт,
// запустивший анимацию в onUpdate, видит её значения в onLateUpdate. По
// игровому времени, с паузой и замедлением; unscaled - по часам (меню во
// время паузы). Пока ничего не играет, проигрыватель ничего не пишет:
// свойства хранят значения скриптов и сцены. Идущая анимация не
// сохраняется: перезагрузка начинает со свойств (autoplay).
class YQLORA_API AnimationPlayer final : public Component {
public:
    YQLORA_TYPE(AnimationPlayer, Component)

    // Анимации этого проигрывателя: из них выбирают в редакторе и по имени.
    std::vector<Ref<AnimationData>> animations;
    // Запускается в начале игры (onStart); пусто - ничего.
    Ref<AnimationData> autoplay;
    // Множитель времени; отрицательная скорость играет назад.
    float speed = 1.0f;
    NodeRef root;
    bool unscaled = false;
    std::vector<AnimationLayer> layers;

    // Основная анимация с loop None дошла до конца (или до начала, если играет назад).
    Event<> onFinished;

    // Основная анимация с начала (с конца при отрицательной скорости),
    // сразу. Анимация из кода - через addRuntimeAnimation.
    void play(Ref<AnimationData> animation);
    // Основная анимация с начала, плавным переходом за seconds: прежняя
    // теряет вес, новая набирает.
    void crossFade(Ref<AnimationData> animation, float seconds);
    // Останавливает основную анимацию и ставит время в начало; значения
    // остаются как есть.
    void stop();
    void pause();
    void resume();
    // Ставит время основной анимации; значения этого момента пишутся в
    // ближайшем update, и на паузе тоже. События между прежним и новым
    // временем не вызываются.
    void seek(float seconds);

    // Анимация на слое layer (по имени в layers) с переходом за seconds.
    // false - такого слоя нет.
    bool playLayer(std::string_view layer, Ref<AnimationData> animation, float seconds);
    // Слой отпускает свою анимацию за seconds.
    bool stopLayer(std::string_view layer, float seconds);
    bool setLayerWeight(std::string_view layer, float weight);

    // Время основной анимации.
    float time() const;
    // Основная идёт: запущена, не на паузе и не кончилась.
    bool isPlaying() const;
    bool isPaused() const;
    // Последняя запущенная основная анимация (и после stop); пусто, если её не запускали.
    Ref<AnimationData> current() const;
    // Длина основной анимации; 0, если её нет.
    float length() const;
    // Длина анимации animation, секунды; 0, если она не загружена. Скрипт
    // снимает слой с разовым движением (удар) через столько секунд.
    float length(const Ref<AnimationData>& animation) const;

    void onStart() override;

    // Шаг времени из AnimationSystem: двигает время на deltaSeconds (уже с
    // учётом шкалы или по часам), смешивает и пишет значения, вызывает события.
    void advance(float deltaSeconds);

    // Пути дорожек разберутся заново перед следующей записью: дерево изменилось.
    void invalidateBinding();

private:
    // Анимация на слое: время, вес и привязка. У слоя их несколько, пока
    // идёт переход: последняя набирает вес, прежние его теряют.
    struct State {
        Ref<AnimationData> animation;
        float time = 0.0f;
        // У PingPong: 1 вперёд, -1 назад.
        float direction = 1.0f;
        bool playing = true;
        float weight = 1.0f;
        // Вес в секунду: больше нуля - набирает, меньше - теряет.
        float fade = 0.0f;
        std::optional<AnimationBinding> binding;
        std::uint64_t boundRevision = 0;
        // Первый кадр анимации: от него считает прибавку слой Additive.
        AnimationPose reference;
    };

    struct LayerState {
        std::vector<State> states;
        bool paused = false;
        // Значения надо записать и без хода времени (seek).
        bool dirty = false;
    };

    const AnimationData* data(const Ref<AnimationData>& animation, std::uint64_t& revision) const;
    Node* rootNode() const;
    // Слой по номеру: 0 - основной, дальше - layers по порядку.
    LayerState& layerState(std::size_t index);
    std::optional<std::size_t> layerIndex(std::string_view name) const;
    State* newest(std::size_t layer);
    const State* newest(std::size_t layer) const;
    // Новая анимация на слое: переход за seconds (0 - сразу).
    void start(std::size_t layer, Ref<AnimationData> animation, float seconds);
    // Привязка состояния к дереву и его первый кадр; о дорожке без цели -
    // одно сообщение на запуск.
    void bind(State& state, const AnimationData& animation);
    // Время состояния на step; true - анимация без цикла дошла до конца.
    bool step(State& state, const AnimationData& animation, float deltaSeconds, bool events);
    // События с временем в отрезке, который время прошло от from до to;
    // inclusiveEnd - и событие ровно в to (конец без цикла).
    void fireEvents(const AnimationData& animation, float from, float to, bool inclusiveEnd);
    // Поза слоя: его состояния смешаны по весам; false - слою нечего дать.
    bool layerPose(std::size_t layer, AnimationPose& pose, bool& lost);
    // Цель в ветке маски слоя (пустая маска - всё дерево).
    bool masked(const AnimationLayer& layer, const AnimationTarget& target) const;

    std::vector<LayerState> m_layers;
    std::set<std::string> m_reported;
};

// Двигает время проигрывателей сцены в systems.update, после onUpdate.
class YQLORA_API AnimationSystem final : public SceneSystem {
public:
    YQLORA_TYPE(AnimationSystem, SceneSystem)

    using SceneSystem::SceneSystem;

    void update(float deltaSeconds) override;
    void onBranchChanged(Node& node) override;
};

// Анимация из кода как ресурс времени работы: её играют, как анимацию из
// файла (player.play), и меняют, не создавая новую.
YQLORA_API Ref<AnimationData> addRuntimeAnimation(const EngineServices& services, AnimationData animation);
YQLORA_API bool updateRuntimeAnimation(const EngineServices& services, Ref<AnimationData> id, AnimationData animation);
YQLORA_API bool removeRuntimeAnimation(const EngineServices& services, Ref<AnimationData> id);

} // namespace yqlora

YQLORA_RECORD(
    yqlora::AnimationLayer,
    field("name", &yqlora::AnimationLayer::name),
    field("weight", &yqlora::AnimationLayer::weight).range(0.0f, 1.0f),
    field("blend", &yqlora::AnimationLayer::blend),
    field("mask", &yqlora::AnimationLayer::mask),
    field("animation", &yqlora::AnimationLayer::animation)
)
