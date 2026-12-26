#pragma once

#include "yqlora/ai/BehaviorNode.hpp"
#include "yqlora/animation/Animation.hpp"
#include "yqlora/core/Export.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/reflection/Property.hpp"

#include <optional>
#include <random>
#include <string>
#include <string_view>

// Листья движка: действия и проверки, из которых собирают поведение. Цель
// листа - ключ доски: точка (Vector3) или узел (Node), за которым лист следит.
namespace yqlora::behavior {

inline constexpr float kDefaultRepathDistance = 0.5f;
inline constexpr float kDefaultFleeDistance = 8.0f;
inline constexpr float kDefaultWaitSeconds = 1.0f;
// Градусы в секунду.
inline constexpr float kDefaultLookAtTurnSpeed = 360.0f;
// LookAt удаётся, когда до цели осталось меньше стольких градусов.
inline constexpr float kLookAtToleranceDegrees = 5.0f;
inline constexpr float kDefaultAnimationFade = 0.2f;
// Имя агента навигации узла для BehaviorContext::claim и release.
inline constexpr std::string_view kMovementResource = "movement";

// Точка цели по ключу доски: значение-точка или положение узла по ссылке.
// nullopt - ключа нет, он другого типа или узла уже нет.
YQLORA_API std::optional<Vec3> targetPosition(const BehaviorContext& context, std::string_view key);

// Идти к цели через NavigationAgent своего узла. Выполняется, пока агент
// идёт; удача - дошёл; неудача - пути нет, дорогу перегородило или агента
// нет. За узлом-целью путь пересчитывается, когда она отошла дальше
// repathDistance. Прерванный лист останавливает агента.
class YQLORA_API MoveTo final : public BehaviorLeaf {
public:
    YQLORA_TYPE(MoveTo, BehaviorLeaf)

    std::string target;
    float repathDistance = kDefaultRepathDistance;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;
    void onAbort(BehaviorContext& context) override;

private:
    bool m_started = false;
};

// Уйти от угрозы from на distance через NavigationAgent: в точку карты
// навигации в стороне, противоположной угрозе. Удача - уже дальше distance
// или дошёл; неудача - уйти некуда.
class YQLORA_API Flee final : public BehaviorLeaf {
public:
    YQLORA_TYPE(Flee, BehaviorLeaf)

    std::string from;
    float distance = kDefaultFleeDistance;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;
    void onAbort(BehaviorContext& context) override;

private:
    bool m_started = false;
};

// Подождать seconds и ещё случайно до randomSeconds.
class YQLORA_API Wait final : public BehaviorLeaf {
public:
    YQLORA_TYPE(Wait, BehaviorLeaf)

    Wait();

    float seconds = kDefaultWaitSeconds;
    float randomSeconds = 0.0f;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;

private:
    double m_until = 0.0;
    std::minstd_rand m_random;
};

// Повернуть узел вокруг вертикали к цели со скоростью turnSpeed (каждый
// кадр, плавно). Удача - смотрит на цель.
class YQLORA_API LookAt final : public BehaviorLeaf {
public:
    YQLORA_TYPE(LookAt, BehaviorLeaf)

    std::string target;
    float turnSpeed = kDefaultLookAtTurnSpeed;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onFrame(BehaviorContext& context) override;
};

// Сыграть анимацию на AnimationPlayer узла или первого в его ветке: на
// слое layer (пусто - основная) с переходом fade. С waitUntilDone лист выполняется,
// пока анимация не пройдёт один раз; без него сразу удача. Прерванный лист
// убирает анимацию со слоя.
class YQLORA_API PlayAnimation final : public BehaviorLeaf {
public:
    YQLORA_TYPE(PlayAnimation, BehaviorLeaf)

    Ref<AnimationData> animation;
    std::string layer;
    float fade = kDefaultAnimationFade;
    bool waitUntilDone = true;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
    void onStart(BehaviorContext& context) override;
    void onAbort(BehaviorContext& context) override;

private:
    double m_until = 0.0;
    bool m_played = false;
};

// Вызвать метод method компонента component своего узла (пусто - метод
// самого узла): с аргументом из ключа argument, если он задан, и
// результатом в ключ result. Метод вернул false - неудача, иначе удача;
// метода нет или аргумент не подошёл - неудача с сообщением в лог.
class YQLORA_API CallMethod final : public BehaviorLeaf {
public:
    YQLORA_TYPE(CallMethod, BehaviorLeaf)

    std::string component;
    std::string method;
    std::string argument;
    std::string result;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;

private:
    bool m_reported = false;
};

// Записать в ключ key значение ключа copyFrom, а если он не задан - value,
// прочитанное по типу ключа: "true", "12", "0.5", текст, "1 2 3"; у ссылки
// на узел пустое value - очистить. Неудача - значение не читается или не
// того типа.
class YQLORA_API SetValue final : public BehaviorLeaf {
public:
    YQLORA_TYPE(SetValue, BehaviorLeaf)

    std::string key;
    std::string value;
    std::string copyFrom;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
};

// Сообщение в лог: message и, если задан key, значение этого ключа. Удача.
class YQLORA_API Log final : public BehaviorLeaf {
public:
    YQLORA_TYPE(Log, BehaviorLeaf)

    std::string message;
    std::string key;
    log::Level level = log::Level::Info;

protected:
    BehaviorStatus tick(BehaviorContext& context) override;
};

} // namespace yqlora::behavior
