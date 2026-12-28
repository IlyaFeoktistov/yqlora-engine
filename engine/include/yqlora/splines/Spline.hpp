#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

// Отсчётов таблицы длины дуги на отрезок: между ними длина и рамка
// интерполируются.
inline constexpr int kSplineSamplesPerSegment = 32;

// Касательная точки сплайна.
enum class SplineTangent : std::uint8_t {
    // Плавно через соседние точки (Катмулл-Ром); у крайней открытого - к соседу.
    Auto,
    // Прямо к соседней точке: отрезок между двумя Linear - прямая.
    Linear,
    // Свои касательные входа и выхода (inTangent, outTangent).
    Free,
};

// Место на кривой: отрезок (от точки segment к следующей) и доля s на нём.
struct SplineLocation {
    std::size_t segment = 0;
    float s = 0.0f;
};

// Опорная точка сплайна в осях его узла.
struct SplinePoint {
    Vec3 position{0.0f};
    SplineTangent tangent = SplineTangent::Auto;
    // У Free: касательные входа и выхода в осях узла - изменение положения на
    // весь отрезок (длинная касательная - кривая дальше уходит в её сторону).
    Vec3 inTangent{0.0f};
    Vec3 outTangent{0.0f};
    // Крен рамки вокруг кривой в этой точке, градусы (вираж дороги, наклон
    // рельсов); между точками он меняется плавно.
    float roll = 0.0f;

    bool operator==(const SplinePoint&) const = default;
};

// Гладкая кривая через точки в осях узла: путь для предметов и камер,
// дорога, рельс, река, забор. Отрезки между точками - кубики Эрмита с
// касательными точек. Запросы - в мире и по расстоянию вдоль кривой: кривая
// один раз разбивается в таблицу по длине дуги (когда меняются точки или
// узел), поэтому равные шаги расстояния - равные шаги по кривой. Рамка вдоль
// кривой не закручивается сама (вагонетка на петле не вертится), крен
// задают точки.
class YQLORA_API Spline final : public Component {
public:
    YQLORA_TYPE(Spline, Component)

    const std::vector<SplinePoint>& points() const
    {
        return m_points;
    }

    void setPoints(std::vector<SplinePoint> points);

    // Замкнутый: последняя точка соединена с первой, расстояние идёт по кругу.
    bool closed() const
    {
        return m_closed;
    }

    void setClosed(bool closed);

    // Точка point перед номером index (index = points().size() - в конец).
    void insertPoint(std::size_t index, const SplinePoint& point);
    void removePoint(std::size_t index);

    // Отрезков: у открытого на один меньше точек, у замкнутого - столько же.
    std::size_t segmentCount() const;

    // Касательные выхода и входа точки index, как их видит вычисление: у
    // Auto и Linear - по соседям, у Free - свои (оси узла).
    Vec3 outTangentOf(std::size_t index) const;
    Vec3 inTangentOf(std::size_t index) const;
    // Точка отрезка segment на доле s (0..1), оси узла.
    Vec3 localPointOn(std::size_t segment, float s) const;

    // Длина в мире, метры.
    float length() const;
    // Расстояние на доле fraction длины (0 - начало, 1 - конец).
    float distanceAtFraction(float fraction) const;
    // Расстояние от начала до опорной точки index.
    float distanceAtPoint(std::size_t index) const;
    // Точка, единичная касательная (куда идёт кривая), единичный верх
    // рамки и вся рамка (взгляд -Z вдоль касательной, верх +Y) на расстоянии
    // distance от начала, в мире. Открытый сплайн держится концов,
    // замкнутый идёт по кругу. Без точек - узел.
    Vec3 pointAt(float distance) const;
    Vec3 tangentAt(float distance) const;
    Vec3 upAt(float distance) const;
    Pose frameAt(float distance) const;
    // Расстояние вдоль кривой до её точки, ближайшей к point (мир).
    float nearestDistance(const Vec3& point) const;
    // Отрезок и доля на нём на расстоянии distance (правка кривой в редакторе).
    SplineLocation locationAt(float distance) const;

    // Точки или замкнутость сменились: то, что построено вдоль сплайна,
    // перестраивается (и в редакторе).
    Event<> onChanged;

private:
    struct Sample {
        float distance = 0.0f;
        std::uint32_t segment = 0;
        float s = 0.0f;
        Vec3 position{0.0f};
        Vec3 up{0.0f, 1.0f, 0.0f};
    };
    struct Table {
        std::vector<Sample> samples;
        Mat4 world{0.0f};
        std::uint64_t revision = 0;
        bool built = false;
    };
    // Где на кривой расстояние distance: отрезок, доля и верх рамки.
    struct Place {
        std::uint32_t segment = 0;
        float s = 0.0f;
        Vec3 up{0.0f, 1.0f, 0.0f};
    };

    const Table& table() const;
    Mat4 world() const;
    Place placeAt(float distance) const;
    Vec3 worldPointOn(std::uint32_t segment, float s) const;
    Vec3 worldDerivativeOn(std::uint32_t segment, float s) const;
    // Длина отрезка segment от доли from до to в мире.
    float arcLength(std::uint32_t segment, float from, float to) const;
    float wrap(float distance) const;

    std::vector<SplinePoint> m_points;
    bool m_closed = false;
    std::uint64_t m_revision = 1;
    mutable Table m_table;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::SplineTangent, "Auto", "Linear", "Free")

YQLORA_RECORD(
    yqlora::SplinePoint,
    field("position", &yqlora::SplinePoint::position),
    field("tangent", &yqlora::SplinePoint::tangent),
    field("inTangent", &yqlora::SplinePoint::inTangent).shownWhen("tangent", {"Free"}),
    field("outTangent", &yqlora::SplinePoint::outTangent).shownWhen("tangent", {"Free"}),
    field("roll", &yqlora::SplinePoint::roll)
)
