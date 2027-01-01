#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <span>
#include <vector>

namespace yqlora {

class Rope;
struct MeshData;

// Частицы верёвки в покое, в мире: поровну от узла верёвки до конца -
// endPosition в осях узла у закреплённого конца, точки на length вдоль
// взгляда узла у свободного. Вне сцены - пусто.
YQLORA_API std::vector<Vec3> ropeRestPoints(const Rope& rope);

// Трубка вдоль линии points (в осях узла): sides граней по окружности
// радиуса radius, рамки переносятся вдоль линии без скручивания, концы
// закрыты крышками. u - по окружности, v - вдоль длины в окружностях
// трубки, поэтому текстура не растягивается. Меньше двух точек - пусто.
YQLORA_API MeshData ropeTube(std::span<const Vec3> points, float radius, int sides);

// Точка на доле t длины ломаной points.
YQLORA_API Vec3 pointAlong(std::span<const Vec3> points, float t);

} // namespace yqlora
