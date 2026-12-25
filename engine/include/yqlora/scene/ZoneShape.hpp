#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Record.hpp"

#include <cstdint>

namespace yqlora {

class Node3D;

enum class ZoneShapeType : std::uint8_t {
    // Везде, без места.
    Global,
    Box,
    Sphere,
};

inline constexpr float kDefaultZoneRadius = 5.0f;
inline constexpr float kDefaultZoneBlend = 2.0f;

// Форма зоны на узле (отзвук, фон, ветер): где она действует и как гаснет
// снаружи. Размеры - в осях узла, его масштаб их растягивает.
struct ZoneShape {
    ZoneShapeType type = ZoneShapeType::Box;
    // Box: размер по осям узла, метры.
    Vec3 size{2.0f * kDefaultZoneRadius};
    // Sphere: радиус, метры.
    float radius = kDefaultZoneRadius;
    // Ширина края снаружи формы, метры: вес зоны падает от 1 на её границе до
    // 0 на таком расстоянии от неё.
    float blendDistance = kDefaultZoneBlend;

    bool operator==(const ZoneShape&) const = default;
};

// Вес зоны shape узла node в точке point (мир): 1 внутри, линейно до 0 по
// краю blendDistance, 0 дальше.
YQLORA_API float zoneWeight(const ZoneShape& shape, const Node3D& node, const Vec3& point);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::ZoneShapeType, "Global", "Box", "Sphere")

YQLORA_RECORD(
    yqlora::ZoneShape,
    field("type", &yqlora::ZoneShape::type),
    field("size", &yqlora::ZoneShape::size).shownWhen("type", {"Box"}),
    field("radius", &yqlora::ZoneShape::radius).min(0.0f).shownWhen("type", {"Sphere"}),
    field("blendDistance", &yqlora::ZoneShape::blendDistance).min(0.0f).shownWhen("type", {"Box", "Sphere"})
)
