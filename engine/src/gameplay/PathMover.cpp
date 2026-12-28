#include "yqlora/gameplay/PathMover.hpp"

#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/splines/Spline.hpp"

#include <algorithm>

namespace yqlora {

void PathMover::setSpeed(float metersPerSecond)
{
    m_speed = std::max(metersPerSecond, 0.0f);
}

void PathMover::setSegmentSeconds(float seconds)
{
    m_segmentSeconds = std::max(seconds, 0.0f);
}

void PathMover::setWait(float seconds)
{
    m_wait = std::max(seconds, 0.0f);
}

int PathMover::pointCount() const
{
    return static_cast<int>(m_path.size());
}

namespace {

// Путь из положения узла и найденных точек, как они стоят сейчас.
std::vector<Pose> currentPath(const Node3D& node, const std::vector<NodeRef>& points)
{
    std::vector<Pose> path{poseOf(node.worldMatrix())};
    const Scene* scene = node.scene();
    for (const NodeRef& point : points) {
        if (const Node3D* found = scene ? scene->find<Node3D>(point) : nullptr) {
            path.push_back(poseOf(found->worldMatrix()));
        }
    }

    return path;
}

} // namespace

const Spline* PathMover::findSpline() const
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;

    return scene ? scene->find(m_spline) : nullptr;
}

void PathMover::takePath()
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    if (!m_path.empty() || !node || !node->scene()) {
        return;
    }
    if (const Spline* spline = findSpline(); spline && spline->segmentCount() > 0) {
        for (std::size_t i = 0; i < spline->points().size(); ++i) {
            m_path.push_back(spline->frameAt(spline->distanceAtPoint(i)));
        }

        return;
    }
    m_path = currentPath(*node, m_points);
}

std::pair<float, float> PathMover::splineSpan(const Spline& spline) const
{
    const float from = spline.distanceAtPoint(static_cast<std::size_t>(m_from));
    // Замкнутый: от последней точки к первой - через стык, на всю длину.
    const bool overSeam = spline.closed() && m_from == pointCount() - 1 && m_to == 0;
    const float to = overSeam ? spline.length() : spline.distanceAtPoint(static_cast<std::size_t>(m_to));

    return {from, to};
}

std::vector<Vec3> PathMover::pathPoints() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());
    const std::vector<Pose> path = !m_path.empty() || !node ? m_path : currentPath(*node, m_points);
    std::vector<Vec3> points;
    points.reserve(path.size());
    for (const Pose& pose : path) {
        points.push_back(pose.position);
    }

    return points;
}

std::optional<int> PathMover::nextPoint()
{
    const int last = pointCount() - 1;
    if (m_goal) {
        return m_from + (*m_goal > m_from ? 1 : -1);
    }
    switch (m_mode) {
    case PathMode::Once: return m_from < last ? std::optional(m_from + 1) : std::nullopt;
    case PathMode::Loop: return m_from < last ? m_from + 1 : 0;
    case PathMode::PingPong:
        if (m_from + m_direction < 0 || m_from + m_direction > last) {
            m_direction = -m_direction;
        }

        return m_from + m_direction;
    }

    return std::nullopt;
}

void PathMover::start()
{
    if (!m_moving) {
        m_moving = true;
        onStarted.emit();
    }
}

void PathMover::play()
{
    takePath();
    if (pointCount() < 2) {
        return;
    }
    m_goal.reset();
    if (m_from == m_to) {
        const auto next = nextPoint();
        if (!next) {
            return;
        }
        m_to = *next;
    }
    start();
}

void PathMover::stop()
{
    m_moving = false;
}

void PathMover::goTo(int index)
{
    takePath();
    if (index < 0 || index >= pointCount()) {
        return;
    }
    if (m_from == m_to) {
        if (index == m_from) {
            return;
        }
        m_goal = index;
        m_to = *nextPoint();
        m_waiting = 0.0f;
        start();

        return;
    }
    // Посреди отрезка: цель позади - развернуться на месте.
    const bool forward = m_to > m_from;
    if ((forward && index <= m_from) || (!forward && index >= m_from)) {
        std::swap(m_from, m_to);
        m_progress = 1.0f - m_progress;
    }
    m_goal = index;
    start();
}

void PathMover::toggle()
{
    takePath();
    const int last = pointCount() - 1;
    if (last < 1) {
        return;
    }
    const bool towardEnd = m_from == m_to ? m_from == last : m_to > m_from;
    goTo(towardEnd ? 0 : last);
}

float PathMover::segmentLength() const
{
    if (const Spline* spline = findSpline(); spline && spline->segmentCount() > 0) {
        const auto [from, to] = splineSpan(*spline);

        return std::abs(to - from);
    }

    return glm::distance(
        m_path[static_cast<std::size_t>(m_from)].position,
        m_path[static_cast<std::size_t>(m_to)].position
    );
}

void PathMover::place(float t)
{
    auto* node = dynamic_cast<Node3D*>(owner());
    if (!node) {
        return;
    }
    Pose pose;
    if (const Spline* spline = findSpline(); spline && spline->segmentCount() > 0) {
        const auto [from, to] = splineSpan(*spline);
        const float distance = from + (to - from) * math::ease(m_easing, t);
        pose = spline->frameAt(distance);
        // Назад по кривой - лицом по ходу.
        if (to < from) {
            pose.rotation = pose.rotation * glm::angleAxis(glm::pi<float>(), Vec3(0.0f, 1.0f, 0.0f));
        }
    } else {
        const Pose& from = m_path[static_cast<std::size_t>(m_from)];
        const Pose& to = m_path[static_cast<std::size_t>(m_to)];
        pose = blendPoses(from, to, math::ease(m_easing, t));
    }
    const Quat rotation = m_rotate ? pose.rotation : poseOf(node->worldMatrix()).rotation;
    // Узел с кинематическим телом: тело идёт за узлом и везёт стоящих на нём.
    node->setWorldMatrix(worldWithPose(node->worldMatrix(), {pose.position, rotation}));
}

void PathMover::arrive()
{
    m_from = m_to;
    m_progress = 0.0f;
    onArrived.emit(m_from);
    if (m_goal && m_from == *m_goal) {
        m_goal.reset();
        m_moving = false;

        return;
    }
    const auto next = nextPoint();
    if (!next) {
        m_moving = false;

        return;
    }
    m_to = *next;
    m_waiting = m_goal ? 0.0f : m_wait;
}

void PathMover::onUpdate(float deltaSeconds)
{
    takePath();
    if (!std::exchange(m_started, true) && m_autostart) {
        play();
    }
    if (!m_moving || m_from == m_to) {
        return;
    }
    if (m_waiting > 0.0f) {
        m_waiting -= deltaSeconds;
        if (m_waiting > 0.0f) {
            return;
        }
        deltaSeconds = -m_waiting;
        m_waiting = 0.0f;
    }
    // Скорость 0 - стоит; отрезок нулевой длины проходится сразу.
    if (m_timing == PathTiming::Speed && m_speed <= 0.0f) {
        return;
    }
    // Остаток кадра за точкой идёт на следующий отрезок, если стоянки нет:
    // на частом кадре и на редком узел проходит точки с той же скоростью.
    for (int segment = 0; segment <= pointCount() && m_moving && m_from != m_to; ++segment) {
        const float seconds = m_timing == PathTiming::Speed ? segmentLength() / m_speed : m_segmentSeconds;
        const float progress = seconds > 0.0f ? m_progress + deltaSeconds / seconds : 1.0f;
        if (progress < 1.0f) {
            m_progress = progress;
            place(m_progress);

            return;
        }
        deltaSeconds = seconds > 0.0f ? (progress - 1.0f) * seconds : deltaSeconds;
        place(1.0f);
        arrive();
        if (m_waiting > 0.0f) {
            return;
        }
    }
}

} // namespace yqlora
