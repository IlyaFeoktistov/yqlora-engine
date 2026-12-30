#include "yqlora/splines/Spline.hpp"

#include "yqlora/scene/Node3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace yqlora {

namespace {

// Короче этого вектор считается нулевым (касательная, шаг между отсчётами).
constexpr float kTiny = 1e-8f;
// Шагов уточнения ближайшей точки золотым сечением: окно сужается в 1.6
// раза за шаг, от шага таблицы до долей миллиметра.
constexpr int kNearestRefineSteps = 24;
constexpr float kGoldenShare = 0.618034f;
// Квадратура Гаусса - Лежандра на 5 узлов (на отрезке -1..1): длина куска
// кривой - интеграл модуля производной, точный для гладкой кривой.
constexpr float kGaussNodes[] = {0.0f, -0.5384693f, 0.5384693f, -0.9061798f, 0.9061798f};
constexpr float kGaussWeights[] = {0.5688889f, 0.4786287f, 0.4786287f, 0.2369269f, 0.2369269f};
// Шагов Ньютона, которыми доля отрезка подгоняется под расстояние.
constexpr int kArcNewtonSteps = 3;

Vec3 orthogonalUp(const Vec3& tangent, const Vec3& wanted)
{
    Vec3 up = wanted - tangent * glm::dot(wanted, tangent);
    if (glm::dot(up, up) < kTiny) {
        // Вдоль верха мира верхом берётся мировая -Z, как у lookRotation.
        const Vec3 fallback = math::kWorldForward;
        up = fallback - tangent * glm::dot(fallback, tangent);
    }

    return glm::normalize(up);
}

// v, повёрнутый вокруг единичной оси axis на angle радиан (Родриг).
Vec3 rotateAround(const Vec3& v, const Vec3& axis, float angle)
{
    return v * std::cos(angle) + glm::cross(axis, v) * std::sin(angle)
           + axis * glm::dot(axis, v) * (1.0f - std::cos(angle));
}

} // namespace

void Spline::setPoints(std::vector<SplinePoint> points)
{
    m_points = std::move(points);
    ++m_revision;
    onChanged.emit();
}

void Spline::setClosed(bool closed)
{
    m_closed = closed;
    ++m_revision;
    onChanged.emit();
}

void Spline::insertPoint(std::size_t index, const SplinePoint& point)
{
    m_points.insert(m_points.begin() + static_cast<std::ptrdiff_t>(std::min(index, m_points.size())), point);
    ++m_revision;
    onChanged.emit();
}

void Spline::removePoint(std::size_t index)
{
    if (index < m_points.size()) {
        m_points.erase(m_points.begin() + static_cast<std::ptrdiff_t>(index));
        ++m_revision;
        onChanged.emit();
    }
}

std::size_t Spline::segmentCount() const
{
    if (m_points.size() < 2) {
        return 0;
    }

    return m_closed ? m_points.size() : m_points.size() - 1;
}

Vec3 Spline::outTangentOf(std::size_t index) const
{
    const std::size_t count = m_points.size();
    const SplinePoint& point = m_points.at(index);
    const bool hasNext = m_closed || index + 1 < count;
    const bool hasPrevious = m_closed || index > 0;
    const Vec3& here = point.position;
    const Vec3 next = hasNext ? m_points[(index + 1) % count].position : here;
    const Vec3 previous = hasPrevious ? m_points[(index + count - 1) % count].position : here;
    switch (point.tangent) {
    case SplineTangent::Free: return point.outTangent;
    case SplineTangent::Linear: return hasNext ? next - here : here - previous;
    case SplineTangent::Auto: return hasNext && hasPrevious ? (next - previous) * math::kHalf : next - previous;
    }

    return Vec3(0.0f);
}

Vec3 Spline::inTangentOf(std::size_t index) const
{
    const std::size_t count = m_points.size();
    const SplinePoint& point = m_points.at(index);
    const bool hasPrevious = m_closed || index > 0;
    const Vec3& here = point.position;
    const Vec3 previous = hasPrevious ? m_points[(index + count - 1) % count].position : here;
    switch (point.tangent) {
    case SplineTangent::Free: return point.inTangent;
    case SplineTangent::Linear: {
        const bool hasNext = m_closed || index + 1 < count;
        const Vec3 next = hasNext ? m_points[(index + 1) % count].position : here;

        return hasPrevious ? here - previous : next - here;
    }
    case SplineTangent::Auto: return outTangentOf(index);
    }

    return Vec3(0.0f);
}

Vec3 Spline::localPointOn(std::size_t segment, float s) const
{
    const std::size_t a = segment;
    const std::size_t b = (segment + 1) % m_points.size();

    return math::hermite(m_points[a].position, outTangentOf(a), m_points[b].position, inTangentOf(b), s);
}

Mat4 Spline::world() const
{
    const auto* node = dynamic_cast<const Node3D*>(owner());

    return node ? node->worldMatrix() : Mat4(1.0f);
}

Vec3 Spline::worldPointOn(std::uint32_t segment, float s) const
{
    return Vec3(world() * Vec4(localPointOn(segment, s), 1.0f));
}

Vec3 Spline::worldDerivativeOn(std::uint32_t segment, float s) const
{
    const std::size_t a = segment;
    const std::size_t b = (segment + 1) % m_points.size();
    const Vec3
        local = math::hermiteDerivative(m_points[a].position, outTangentOf(a), m_points[b].position, inTangentOf(b), s);

    return Mat3(world()) * local;
}

float Spline::arcLength(std::uint32_t segment, float from, float to) const
{
    const float half = (to - from) * math::kHalf;
    const float middle = (to + from) * math::kHalf;
    float sum = 0.0f;
    for (std::size_t i = 0; i < std::size(kGaussNodes); ++i) {
        sum += kGaussWeights[i] * glm::length(worldDerivativeOn(segment, middle + half * kGaussNodes[i]));
    }

    return sum * half;
}

const Spline::Table& Spline::table() const
{
    const Mat4 placed = world();
    if (m_table.built && m_table.revision == m_revision && m_table.world == placed) {
        return m_table;
    }
    m_table = Table{.samples = {}, .world = placed, .revision = m_revision, .built = true};
    const std::size_t segments = segmentCount();
    if (segments == 0) {
        return m_table;
    }
    std::vector<Sample>& samples = m_table.samples;
    std::vector<Vec3> tangents;
    const auto add = [&](std::uint32_t segment, float s) {
        Sample sample{.segment = segment, .s = s, .position = worldPointOn(segment, s)};
        if (!samples.empty()) {
            const Sample& previous = samples.back();
            // Предыдущий отсчёт - на этом же отрезке, кроме первого отсчёта
            // нового отрезка: он совпадает с концом прежнего.
            sample.distance = previous.distance
                              + (previous.segment == segment ? arcLength(segment, previous.s, s)
                                                             : arcLength(previous.segment, previous.s, 1.0f));
        }
        const Vec3 derivative = worldDerivativeOn(segment, s);
        tangents.push_back(
            glm::dot(derivative, derivative) > kTiny ? glm::normalize(derivative)
            : tangents.empty()                       ? Vec3(0.0f, 0.0f, -1.0f)
                                                     : tangents.back()
        );
        samples.push_back(sample);
    };
    for (std::uint32_t segment = 0; segment < segments; ++segment) {
        for (int step = 0; step < kSplineSamplesPerSegment; ++step) {
            add(segment, static_cast<float>(step) / static_cast<float>(kSplineSamplesPerSegment));
        }
    }
    add(static_cast<std::uint32_t>(segments - 1), 1.0f);

    // Рамка без собственной закрутки: двойное отражение (Wang, Juttler,
    // Zheng, Liu, "Computation of Rotation Minimizing Frames", 2008).
    samples.front().up = orthogonalUp(tangents.front(), math::kWorldUp);
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const Vec3 step = samples[i + 1].position - samples[i].position;
        const float stepSquared = glm::dot(step, step);
        Vec3 up = samples[i].up;
        if (stepSquared > kTiny) {
            const Vec3 reflectedUp = up - step * (2.0f / stepSquared * glm::dot(step, up));
            const Vec3 reflectedTangent = tangents[i] - step * (2.0f / stepSquared * glm::dot(step, tangents[i]));
            const Vec3 second = tangents[i + 1] - reflectedTangent;
            const float secondSquared = glm::dot(second, second);
            up = secondSquared > kTiny ? reflectedUp - second * (2.0f / secondSquared * glm::dot(second, reflectedUp))
                                       : reflectedUp;
        }
        samples[i + 1].up = orthogonalUp(tangents[i + 1], up);
    }
    const float total = samples.back().distance;
    // Замкнутый: рамка, обойдя круг, разошлась с начальной на угол - он
    // разносится по длине, чтобы на стыке не было скачка.
    if (m_closed && total > 0.0f) {
        const Vec3& axis = tangents.front();
        const Vec3& start = samples.front().up;
        const Vec3& end = samples.back().up;
        const float twist = std::atan2(glm::dot(glm::cross(end, start), axis), glm::dot(end, start));
        for (std::size_t i = 0; i < samples.size(); ++i) {
            samples[i].up = rotateAround(samples[i].up, tangents[i], twist * samples[i].distance / total);
        }
    }
    // Крен точек: между ними меняется плавно.
    for (std::size_t i = 0; i < samples.size(); ++i) {
        Sample& sample = samples[i];
        const float from = m_points[sample.segment].roll;
        const float to = m_points[(sample.segment + 1) % m_points.size()].roll;
        const float roll = glm::radians(math::hermite(from, 0.0f, to, 0.0f, sample.s));
        sample.up = orthogonalUp(tangents[i], rotateAround(sample.up, tangents[i], roll));
    }

    return m_table;
}

float Spline::length() const
{
    const Table& found = table();

    return found.samples.empty() ? 0.0f : found.samples.back().distance;
}

float Spline::distanceAtFraction(float fraction) const
{
    return fraction * length();
}

float Spline::distanceAtPoint(std::size_t index) const
{
    const std::vector<Sample>& samples = table().samples;
    if (samples.empty() || index == 0) {
        return 0.0f;
    }
    if (index >= segmentCount()) {
        return samples.back().distance;
    }

    return samples[index * kSplineSamplesPerSegment].distance;
}

float Spline::wrap(float distance) const
{
    const float total = length();
    if (total <= 0.0f) {
        return 0.0f;
    }
    if (m_closed) {
        const float wrapped = std::fmod(distance, total);

        return wrapped < 0.0f ? wrapped + total : wrapped;
    }

    return std::clamp(distance, 0.0f, total);
}

Spline::Place Spline::placeAt(float distance) const
{
    const std::vector<Sample>& samples = table().samples;
    const float wanted = wrap(distance);
    const auto after = std::ranges::upper_bound(samples, wanted, {}, &Sample::distance);
    const std::size_t right = std::clamp<std::size_t>(after - samples.begin(), 1, samples.size() - 1);
    const Sample& a = samples[right - 1];
    const Sample& b = samples[right];
    const float span = b.distance - a.distance;
    const float share = span > 0.0f ? std::clamp((wanted - a.distance) / span, 0.0f, 1.0f) : 0.0f;
    // Следующий отсчёт - начало следующего отрезка: это доля 1 этого.
    const float endS = b.segment == a.segment ? b.s : 1.0f;
    // Первое приближение - по доле расстояния, потом Ньютон по длине дуги:
    // скорость кривой внутри куска меняется, и линейная доля дала бы
    // неровные шаги.
    float s = a.s + (endS - a.s) * share;
    const float target = wanted - a.distance;
    for (int step = 0; step < kArcNewtonSteps; ++step) {
        const float speed = glm::length(worldDerivativeOn(a.segment, s));
        if (speed <= kTiny) {
            break;
        }
        s = std::clamp(s - (arcLength(a.segment, a.s, s) - target) / speed, a.s, endS);
    }

    return {
        .segment = a.segment,
        .s = s,
        .up = glm::mix(a.up, b.up, share),
    };
}

SplineLocation Spline::locationAt(float distance) const
{
    if (segmentCount() == 0) {
        return {};
    }
    const Place place = placeAt(distance);

    return {.segment = place.segment, .s = place.s};
}

Vec3 Spline::pointAt(float distance) const
{
    if (segmentCount() == 0) {
        return m_points.empty() ? Vec3(world()[3]) : Vec3(world() * Vec4(m_points.front().position, 1.0f));
    }
    const Place place = placeAt(distance);

    return worldPointOn(place.segment, place.s);
}

Vec3 Spline::tangentAt(float distance) const
{
    if (segmentCount() == 0) {
        return math::kWorldForward;
    }
    const Place place = placeAt(distance);
    const Vec3 derivative = worldDerivativeOn(place.segment, place.s);

    return glm::dot(derivative, derivative) > kTiny ? glm::normalize(derivative) : math::kWorldForward;
}

Vec3 Spline::upAt(float distance) const
{
    if (segmentCount() == 0) {
        return math::kWorldUp;
    }

    return orthogonalUp(tangentAt(distance), placeAt(distance).up);
}

Pose Spline::frameAt(float distance) const
{
    const Vec3 tangent = tangentAt(distance);

    return {
        .position = pointAt(distance),
        .rotation = lookRotation(tangent, upAt(distance)).value_or(Quat(1.0f, 0.0f, 0.0f, 0.0f)),
    };
}

float Spline::nearestDistance(const Vec3& point) const
{
    const std::vector<Sample>& samples = table().samples;
    if (samples.size() < 2) {
        return 0.0f;
    }
    // Ближайший отрезок таблицы, потом - уточнение на самой кривой.
    float best = 0.0f;
    float bestSquared = std::numeric_limits<float>::max();
    float window = 0.0f;
    for (std::size_t i = 0; i + 1 < samples.size(); ++i) {
        const Vec3 chord = samples[i + 1].position - samples[i].position;
        const float chordSquared = glm::dot(chord, chord);
        const float share = chordSquared > kTiny
                                ? std::clamp(glm::dot(point - samples[i].position, chord) / chordSquared, 0.0f, 1.0f)
                                : 0.0f;
        const Vec3 closest = samples[i].position + chord * share;
        const float squared = glm::dot(point - closest, point - closest);
        if (squared < bestSquared) {
            bestSquared = squared;
            best = samples[i].distance + (samples[i + 1].distance - samples[i].distance) * share;
            window = samples[i + 1].distance - samples[i].distance;
        }
    }
    const auto gap = [&](float distance) {
        const Vec3 offset = pointAt(distance) - point;

        return glm::dot(offset, offset);
    };
    float low = m_closed ? best - window : std::max(best - window, 0.0f);
    float high = m_closed ? best + window : std::min(best + window, length());
    for (int step = 0; step < kNearestRefineSteps; ++step) {
        const float first = high - (high - low) * kGoldenShare;
        const float second = low + (high - low) * kGoldenShare;
        if (gap(first) < gap(second)) {
            high = second;
        } else {
            low = first;
        }
    }

    return wrap((low + high) * math::kHalf);
}

} // namespace yqlora
