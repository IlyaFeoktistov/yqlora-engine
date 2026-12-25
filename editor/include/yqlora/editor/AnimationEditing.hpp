#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/animation/AnimationBinding.hpp"
#include "yqlora/editor/Command.hpp"
#include "yqlora/editor/CurveEditing.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class AnimationPlayer;
class Component;
class Node;
class Scene;
class TypeRegistry;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Шаг привязки времени ключей по умолчанию, секунды.
inline constexpr float kDefaultAnimationSnapStep = 0.1f;
// Ключи ближе этого по времени - один ключ.
inline constexpr float kKeyTimeEpsilon = 1.0e-4f;

// Ключ дорожки по номерам: дорожка и ключ в ней.
struct KeyRef {
    std::size_t track = 0;
    std::size_t key = 0;

    auto operator<=>(const KeyRef&) const = default;
};

// Чем дорожка называет своё свойство: узел путём от корня проигрывателя,
// компонент ("Light3D#1"), имя свойства.
struct TrackAddress {
    std::string node;
    std::string component;
    std::string property;

    bool operator==(const TrackAddress&) const = default;
};

// Ключи, скопированные из анимации: время каждого - от самого раннего.
struct CopiedKeys {
    struct Key {
        TrackAddress address;
        PropertyType type = PropertyType::Float;
        float offset = 0.0f;
        AnimationKey key;
    };

    std::vector<Key> keys;
};

// Операции над данными анимации, без сцены и истории: их зовут команды
// панели "Анимация", и они проверяются тестами отдельно.

// time, привязанное к шагу step; step <= 0 - как есть.
float snapTime(float time, float step);

// Номер дорожки address; nullopt, если такой нет.
std::optional<std::size_t> findTrack(const AnimationData& animation, const TrackAddress& address);

// Ставит ключ value в time дорожке address (создаёт её с типом type): ключ
// в то же время заменяется. Угол (angle) пишется ближайшим к соседнему ключу
// с точностью до 360 градусов по каждой оси: после 350 ключ 10 становится 370,
// и поворот идёт через 0. Ссылка на ключ.
KeyRef setKey(
    AnimationData& animation,
    const TrackAddress& address,
    PropertyType type,
    float time,
    PropertyValue value,
    bool angle
);

// Удаляет ключи; дорожки без ключей остаются (их удаляют явно).
void deleteKeys(AnimationData& animation, std::span<const KeyRef> keys);

// Сдвигает ключи на delta (с привязкой к step), не раньше 0. Ключ дорожки,
// на чьё время встал сдвинутый, уходит. Новые ссылки на сдвинутые ключи.
std::vector<KeyRef> moveKeys(AnimationData& animation, std::span<const KeyRef> keys, float delta, float step);

void setTangent(AnimationData& animation, std::span<const KeyRef> keys, CurveTangent tangent);

CopiedKeys copyKeys(const AnimationData& animation, std::span<const KeyRef> keys);

// Ставит скопированные ключи от time; ссылки на поставленные.
std::vector<KeyRef> pasteKeys(AnimationData& animation, const CopiedKeys& copied, float time);

// Кривые дорожки (вид кривых панели): у дорожки чисел - кривая на каждое
// число значения, а ключ один на все, поэтому сдвиг ключа по времени
// сдвигает его на всех кривых.

// Кривая числа component (0 - x) дорожки; ключи те же, по порядку.
Curve componentCurve(const AnimationTrack& track, int component);

// Ключ key дорожки - во время time, его число component - value; ключ,
// на чьё время он встал, уходит. Новый номер ключа.
std::size_t moveTrackKey(AnimationTrack& track, std::size_t key, int component, float time, float value);

// Новый ключ в time: число component - value, остальные - как кривые
// дорожки там сейчас, так что форма других кривых не меняется. Его номер.
std::size_t addTrackKey(AnimationTrack& track, int component, float time, float value);

// Касательная ключа на всех кривых; Free начинает с наклонов, что кривые
// там имели, чтобы форма не прыгнула.
void setTrackKeyTangent(AnimationTrack& track, std::size_t key, CurveTangent tangent);

// Окно значений для всех кривых дорожки во времени from..to.
CurveView fitTrackView(const AnimationTrack& track, float from, float to);

// Путь узла node от root ("Body/Arm", пусто - сам root); nullopt, если node
// не в ветке root.
std::optional<std::string> nodePath(const Node& root, const Node& node);

// Имя компонента для дорожки: тип, а второй и дальше такого же типа - с номером.
std::string componentAddress(const Node& node, const Component& component, const TypeRegistry& registry);

// Значение свойства в виде ключа (keyValueType): перечисление - именем
// значения, ссылка на узел - путём от root (пусто, если узел не в ветке).
PropertyValue keyValueOf(const PropertyValue& value, const Property& property, const Node& root, const Scene& scene);

// Есть ли у свойства ключ в момент time, дорожка без ключа там, или ничего:
// кнопка ключа в инспекторе рисуется по этому.
enum class KeyState {
    None,
    Track,
    Key,
};

// Свойство, которое правка меняет: узла (component пуст) или компонента
// по номеру в списке узла. Его значение берётся из сцены после правки.
struct RecordedTarget {
    NodeId node = 0;
    std::optional<std::size_t> component;
    const Property* property = nullptr;
};

// Панель "Анимация" без ImGui: какой проигрыватель и анимация правятся,
// время, выделенные ключи, запись (Rec) и предпросмотр. Правки анимаций
// идут командами в общую историю (отмена и повтор), а в кэш ресурсов -
// сразу, поэтому всё, что играет анимацию, видит их; файлы пишет save
// (Ctrl+S, вместе со сценой). Предпросмотр меняет значения редактируемой
// сцены и возвращает их, когда он кончается и перед всем, что сравнивает
// сцену с файлом или копирует её (withoutPreview), поэтому в файл и в Play
// он не попадает.
class AnimationEditing {
public:
    explicit AnimationEditing(EditorSession& session)
        : m_session(session)
    {
    }

    // Проигрыватель, чьи анимации правятся: выбранный узел или ближайший
    // предок с AnimationPlayer; без такого - никакого (панель предлагает
    // анимировать выбранный). Смена проигрывателя кончает предпросмотр.
    void choosePlayer(const Node* selected);
    AnimationPlayer* player() const;
    // Корень дорожек проигрывателя (его root или узел).
    Node* root() const;

    // Делает node анимированным: новая анимация name.yanim в папке folder
    // проекта, AnimationPlayer на нём (если его ещё нет) с ней в списке, и
    // она сразу на панели. Компонент и список - правки в истории, файл
    // остаётся и после отмены, как созданный в "Файлах". false, если имя не
    // годится или занято.
    bool animate(Node& node, const std::filesystem::path& folder, std::string_view name);

    void setAnimation(ResourceId animation);
    ResourceId animation() const
    {
        return m_animation;
    }

    // Правимая анимация, как её видят все; nullptr - не выбрана или не грузится.
    const AnimationData* data() const;

    float time() const
    {
        return m_time;
    }

    // Новое время показывается на сцене (предпросмотр).
    void setTime(float time);

    float snapStep() const
    {
        return m_snapStep;
    }

    void setSnapStep(float step)
    {
        m_snapStep = step;
    }

    // Предпросмотр: анимация идёт по кадрам редактора с её циклом.
    void playPreview();
    void pausePreview();
    bool previewPlaying() const
    {
        return m_previewPlaying;
    }

    // Возвращает сцене значения до предпросмотра.
    void stopPreview();
    bool previewing() const
    {
        return !m_originals.empty() || m_previewActive;
    }

    // Кадр редактора: идущий предпросмотр двигает время.
    void update(float deltaSeconds);

    // На время action значения предпросмотра убраны со сцены.
    void withoutPreview(const std::function<void()>& action);

    bool recording() const
    {
        return m_recording;
    }

    void setRecording(bool recording);

    std::span<const KeyRef> selection() const
    {
        return m_selection;
    }

    void select(std::vector<KeyRef> keys)
    {
        m_selection = std::move(keys);
    }

    // Правка анимации командой; mergeable - сливается с прошлой такой же,
    // пока не вызван finishEdit (перетаскивание ключей). false - нечего
    // менять или ресурс не правится.
    bool change(const std::function<void(AnimationData&)>& edit, bool mergeable = false);

    // Ключ свойства в текущее время (кнопка инспектора).
    bool addKey(const Node& node, const Component* component, const Property& property);
    KeyState keyState(const Node& node, const Component* component, const Property& property) const;

    // Команда правки сцены, обёрнутая записью: при Rec и выбранной анимации
    // свойства targets, которые она изменила, получают ключи в текущее время
    // одним шагом истории с ней. Без записи - сама команда.
    std::unique_ptr<Command> recorded(std::unique_ptr<Command> command, std::vector<RecordedTarget> targets);

    // Есть анимации, изменённые после записи их файлов.
    bool modified() const;
    // Пишет изменённые анимации в их файлы. false, если какая-то не записалась.
    bool save();
    // Проект закрыт: правки и состояние забываются.
    void clear();

private:
    friend class AnimationChangeCommand;
    friend class RecordedCommand;

    // Адрес дорожки свойства; nullopt, если узел не в ветке корня.
    std::optional<TrackAddress> addressOf(const Node& node, const Component* component, const Property& property) const;
    // Ставит данные id в кэш, помня, что было в файле до первой правки.
    bool replace(ResourceId id, const AnimationData& data);
    void applyPreview();

    EditorSession& m_session;
    NodeId m_playerNode = 0;
    ComponentId m_playerComponent = 0;
    ResourceId m_animation = 0;
    float m_time = 0.0f;
    float m_snapStep = kDefaultAnimationSnapStep;
    bool m_recording = false;
    bool m_previewPlaying = false;
    bool m_previewActive = false;
    std::vector<KeyRef> m_selection;
    // Значения свойств до предпросмотра.
    std::vector<std::pair<AnimationTarget, PropertyValue>> m_originals;
    // Анимации, как они в файлах: до первой правки и после записи.
    std::map<ResourceId, AnimationData> m_saved;
};

// Правка анимации: данные до и после целиком (анимации малы).
class AnimationChangeCommand final : public Command {
public:
    AnimationChangeCommand(ResourceId animation, AnimationData before, AnimationData after, bool mergeable);

    bool apply(EditorSession& session) override;
    void revert(EditorSession& session) override;
    bool merge(const Command& next) override;

    bool changesScene() const override
    {
        return false;
    }

private:
    ResourceId m_animation;
    AnimationData m_before;
    AnimationData m_after;
    bool m_mergeable;
};

// Правка сцены при записи: сама правка и ключи изменённых ею свойств.
class RecordedCommand final : public Command {
public:
    RecordedCommand(
        std::unique_ptr<Command> command,
        std::vector<RecordedTarget> targets,
        ResourceId animation,
        float time
    );

    bool apply(EditorSession& session) override;
    void revert(EditorSession& session) override;
    bool merge(const Command& next) override;

private:
    std::unique_ptr<Command> m_command;
    std::vector<RecordedTarget> m_targets;
    ResourceId m_animation;
    float m_time;
    std::optional<AnimationData> m_before;
    std::optional<AnimationData> m_after;
};

} // namespace yqlora::editor
