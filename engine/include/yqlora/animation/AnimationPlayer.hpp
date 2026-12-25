#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/animation/AnimationBinding.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/SceneSystem.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace yqlora {

class EngineServices;

// Проигрывает анимации (.yanim) на дереве от узла root (пусто - свой узел):
// какая анимация, время, скорость. Время идёт в systems.update, после
// onUpdate скриптов (AnimationSystem): скрипт, запустивший анимацию в
// onUpdate, видит её значения в onLateUpdate. По игровому времени, с паузой
// и замедлением; unscaled - по часам (меню во время паузы).
// Пока ничего не играет, проигрыватель ничего не пишет: свойства хранят
// значения скриптов и сцены. Идущая анимация не сохраняется: перезагрузка
// начинает со свойств (autoplay).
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

    // Анимация с loop None дошла до конца (или до начала, если играет назад).
    Event<> onFinished;

    // С начала (с конца при отрицательной скорости). Анимация из кода -
    // через addRuntimeAnimation.
    void play(Ref<AnimationData> animation);
    // Останавливает и ставит время в начало; значения остаются как есть.
    void stop();
    void pause();
    void resume();
    // Ставит время; значения этого момента пишутся в ближайшем update, и на
    // паузе тоже. События между прежним и новым временем не вызываются.
    void seek(float seconds);

    float time() const
    {
        return m_time;
    }

    // Идёт: запущена, не на паузе и не кончилась.
    bool isPlaying() const
    {
        return m_current.id != 0 && m_playing && !m_paused;
    }

    bool isPaused() const
    {
        return m_paused;
    }

    // Последняя запущенная анимация (и после stop); пусто, если её не запускали.
    Ref<AnimationData> current() const
    {
        return m_current;
    }

    // Длина запущенной анимации; 0, если её нет.
    float length() const;

    void onStart() override;

    // Шаг времени из AnimationSystem: двигает время на deltaSeconds (уже с
    // учётом шкалы или по часам), пишет значения, вызывает события.
    void advance(float deltaSeconds);

    // Пути дорожек разберутся заново перед следующей записью: дерево изменилось.
    void invalidateBinding();

private:
    const AnimationData* data(std::uint64_t& revision) const;
    // Заново привязывает дорожки; о дорожке без цели - одно сообщение на
    // запуск анимации.
    void bind(const AnimationData& animation);
    Node* rootNode() const;
    // События с временем в отрезке, который время прошло от from до to;
    // inclusiveEnd - и событие ровно в to (конец без цикла).
    void fireEvents(const AnimationData& animation, float from, float to, bool inclusiveEnd);
    void finish();

    Ref<AnimationData> m_current;
    float m_time = 0.0f;
    // У PingPong: 1 вперёд, -1 назад.
    float m_direction = 1.0f;
    bool m_playing = false;
    bool m_paused = false;
    // Значения надо записать и без хода времени (seek, новая привязка).
    bool m_dirty = false;
    std::optional<AnimationBinding> m_binding;
    std::uint64_t m_boundRevision = 0;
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
