#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/TimerSystem.hpp"

#include <string>
#include <string_view>
#include <tuple>

namespace yqlora {

class GameTime;
class Cursor;
class Display;
class GameLanguage;
class GraphicsChoice;
class InputBindings;
class Input;
class DebugDraw;
class AudioWorld;
class DecalSystem;
class Node3D;
class NavigationWorld;
class AiWorld;
class PhysicsWorld;
class SaveData;
class SceneRequests;
class Scene;
class Transform3D;
class WindSystem;

// Имя типа скрипта на C++ и его база Script. Ставится в открытой части класса:
//
//   class Player : public yqlora::Script {
//   public:
//       YQLORA_SCRIPT(Player)
//       ...
#define YQLORA_SCRIPT(Class) YQLORA_TYPE(Class, ::yqlora::Script)

// Поля скрипта для инспектора и файла сцены. Внутри класса, в любой его части,
// поэтому перечислить можно и закрытые поля:
//
//   YQLORA_FIELDS(
//       field("speed", &Player::speed).range(0.0f, 100.0f),
//       field("jumpHeight", &Player::m_jumpHeight)
//   )
//
// Имя в field - постоянный идентификатор в файлах; переименованное поле
// помечают .formerly("старое имя"). Атрибуты - как у любого свойства, см.
// PropertyAttributes.
#define YQLORA_FIELDS(...)                                                                                             \
    friend struct ::yqlora::ScriptFields;                                                                              \
    static auto yqloraFields()                                                                                         \
    {                                                                                                                  \
        using ::yqlora::field;                                                                                         \
        using ::yqlora::PropertyHint;                                                                                  \
        return std::tuple(__VA_ARGS__);                                                                                \
    }

// Поведение на C++: компонент с полным жизненным циклом и короткими путями к
// движку. Это база только для C++; скрипты Luau и графы - свои классы
// компонентов (см. docs/architecture/scripting.md).
class YQLORA_API Script : public Component {
public:
    YQLORA_TYPE(Script, Component)

protected:
    // Сам по себе Script не компонент: его наследуют скрипты игры.
    Script() = default;

    // Пути к движку через узел и его сцену; скрипт не владеет ни одной подсистемой.
    // Вызывать, пока скрипт в сцене (с onEnterScene / onEnable до onStop).
    Node& node() const;
    Scene& scene() const;
    // Узел как пространственный: мировое положение, взгляд, setWorldPosition.
    // Узел скрипта должен быть Node3D.
    Node3D& node3D() const;
    // Локальное положение узла, то же условие.
    Transform3D& transform() const;
    // Ввод кадра с действиями из настроек проекта.
    const Input& input() const;
    // Каким игра хочет видеть курсор: Locked для обзора мышью.
    const Cursor& cursor() const;
    // Экран игры: разрешение, режим окна, vsync (меню настроек).
    Display& display() const;
    // Графика игры: тени, их качество, масштаб рендера (меню настроек).
    GraphicsChoice& graphics() const;
    // Переназначение клавиш и кнопок действий ввода (меню настроек).
    InputBindings& inputBindings() const;
    // Язык игры (меню настроек) и перевод текста игры по ключу.
    GameLanguage& language() const;
    std::string tr(std::string_view key) const;
    // Смена сцен: scenes().load(level) - после этого кадра; текущий уровень.
    SceneRequests& scenes() const;
    // Сохранения игры по слотам.
    SaveData& saveData() const;
    // Время игры: delta, шкала, фиксированный шаг.
    const GameTime& time() const;
    // Первый узел сцены с таким именем; nullptr, если нет.
    Node* findNode(std::string_view name) const;
    // Таймеры от имени этого скрипта: timers().after(2.0f, [this] { ... }).
    // Снимаются, когда скрипт уходит из сцены, и ждут, пока он выключен.
    Timers timers();
    // Физический мир сцены: запросы, гравитация, пары без столкновений.
    PhysicsWorld& physics() const;
    // Карты навигации сцены: пути, ближайшая точка карты, луч по карте.
    NavigationWorld& navigation() const;
    // Восприятие персонажей сцены: шумы (noise), отношения фракций.
    AiWorld& ai() const;
    // Звук сцены: разовые звуки (playOneShot), слушатель.
    AudioWorld& audio() const;
    // Недолгие декали сцены: следы пуль и кровь (spawn), предел, очистка.
    DecalSystem& decals() const;
    // Отладочная отрисовка сцены: линии, стрелки и фигуры поверх мира.
    DebugDraw& debugDraw() const;
    // Ветер сцены: velocityAt(position) - скорость ветра в точке.
    WindSystem& wind() const;
};

// Доступ к закрытому списку полей скрипта (YQLORA_FIELDS) для регистрации (ModuleRegistrar).
struct ScriptFields {
    template <typename T>
    static auto of()
    {
        if constexpr (requires { T::yqloraFields(); }) {
            return T::yqloraFields();
        } else {
            return std::tuple<>();
        }
    }
};

} // namespace yqlora
