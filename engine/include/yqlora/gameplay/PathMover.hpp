#pragma once

#include "yqlora/math/Easing.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace yqlora {

class Node3D;
class Spline;

// Как узел проходит путь: Once - до последней точки и стоп; PingPong - туда
// и обратно; Loop - по кругу, от последней точки снова к начальной.
enum class PathMode : std::uint8_t {
    Once,
    PingPong,
    Loop,
};

// Чем задано время на отрезок: Speed - скоростью, м/с; Duration - секундами.
enum class PathTiming : std::uint8_t {
    Speed,
    Duration,
};

inline constexpr float kDefaultPathSpeed = 2.0f;
inline constexpr float kDefaultPathSegmentSeconds = 1.0f;

// Узел едет по пути: начальное положение узла, затем точки points - узлы
// сцены (их видно и двигают в окне сцены). Путь берётся в начале игры:
// точки-дети узла едут вместе с ним, но путь от этого не меняется. С
// кинематическим RigidBody на узле едет тело: платформа везёт тех, кто на
// ней стоит, и толкает ящики. Дверь - одна точка и toggle по событию,
// лифт - точки этажей и goTo. Со сплайном (spline) путь - его опорные точки, а между ними узел едет по кривой с
// ровной скоростью (Speed - метры дуги); с rotate смотрит вдоль кривой, с её
// креном. Loop по замкнутому сплайну идёт по кругу через стык, по открытому
// - обратно по кривой к первой точке.
class YQLORA_API PathMover final : public Component {
public:
    YQLORA_TYPE(PathMover, Component)

    const std::vector<NodeRef>& points() const
    {
        return m_points;
    }

    // Сплайн пути; пустая ссылка - путь по точкам points.
    const ComponentRef<Spline>& spline() const
    {
        return m_spline;
    }

    void setSpline(const ComponentRef<Spline>& spline)
    {
        m_spline = spline;
    }

    void setPoints(const std::vector<NodeRef>& points)
    {
        m_points = points;
    }

    PathMode mode() const
    {
        return m_mode;
    }

    void setMode(PathMode mode)
    {
        m_mode = mode;
    }

    PathTiming timing() const
    {
        return m_timing;
    }

    void setTiming(PathTiming timing)
    {
        m_timing = timing;
    }

    float speed() const
    {
        return m_speed;
    }

    void setSpeed(float metersPerSecond);

    float segmentSeconds() const
    {
        return m_segmentSeconds;
    }

    void setSegmentSeconds(float seconds);

    // Стоянка в каждой точке, с.
    float wait() const
    {
        return m_wait;
    }

    void setWait(float seconds);

    Easing easing() const
    {
        return m_easing;
    }

    void setEasing(Easing easing)
    {
        m_easing = easing;
    }

    // Поворачиваться к повороту точек; выключено - поворот узла не меняется.
    bool rotate() const
    {
        return m_rotate;
    }

    void setRotate(bool rotate)
    {
        m_rotate = rotate;
    }

    // Ехать с начала игры; выключено - стоит до play, toggle или goTo.
    bool autostart() const
    {
        return m_autostart;
    }

    void setAutostart(bool autostart)
    {
        m_autostart = autostart;
    }

    // Ехать по mode с того места, где стоит.
    void play();
    // Встать, где едет.
    void stop();
    // Ехать к другому концу пути и встать там: дверь, лифт на два этажа.
    // Посреди пути - развернуться.
    void toggle();
    // Ехать к точке пути index (0 - начальное положение) и встать там.
    void goTo(int index);

    bool isMoving() const
    {
        return m_moving;
    }

    // Точка, у которой стоит или от которой едет.
    int currentPoint() const
    {
        return m_from;
    }

    // Точки пути в мире: в игре - взятый в её начале путь, иначе - где
    // сейчас стоят узел и точки (гизмо в редакторе).
    std::vector<Vec3> pathPoints() const;

    // Доехал до точки (0 - начальное положение).
    Event<int> onArrived;
    // Тронулся с места.
    Event<> onStarted;

protected:
    void onUpdate(float deltaSeconds) override;

private:
    int pointCount() const;
    // Путь из начального положения и точек; пусто - ещё не взят.
    void takePath();
    // Следующая точка после m_to по mode и направлению; nullopt - конец.
    std::optional<int> nextPoint();
    void start();
    void arrive();
    float segmentLength() const;
    void place(float t);
    // Сплайн пути; nullptr - путь по точкам.
    const Spline* findSpline() const;
    // Расстояния вдоль сплайна от точки m_from до m_to (через стык
    // замкнутого - за длину).
    std::pair<float, float> splineSpan(const Spline& spline) const;

    std::vector<NodeRef> m_points;
    ComponentRef<Spline> m_spline;
    PathMode m_mode = PathMode::PingPong;
    PathTiming m_timing = PathTiming::Speed;
    float m_speed = kDefaultPathSpeed;
    float m_segmentSeconds = kDefaultPathSegmentSeconds;
    float m_wait = 0.0f;
    Easing m_easing = Easing::EaseInOut;
    bool m_rotate = false;
    bool m_autostart = true;

    std::vector<Pose> m_path;
    int m_from = 0;
    int m_to = 0;
    // Доля отрезка m_from -> m_to, 0..1.
    float m_progress = 0.0f;
    float m_waiting = 0.0f;
    bool m_moving = false;
    bool m_started = false;
    // Шаг по номерам точек: +1 вперёд, -1 назад (PingPong, toggle).
    int m_direction = 1;
    // Куда едет по toggle или goTo; nullopt - по mode.
    std::optional<int> m_goal;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::PathMode, "Once", "PingPong", "Loop")
YQLORA_ENUM_NAMES(yqlora::PathTiming, "Speed", "Duration")
