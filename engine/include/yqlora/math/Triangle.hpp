#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

namespace yqlora {

// Ближайшая к point точка треугольника (a, b, c) вместе с его внутренностью
// (Ericson, "Real-Time Collision Detection", 5.1.5).
YQLORA_API Vec3 closestPointOnTriangle(const Vec3& point, const Vec3& a, const Vec3& b, const Vec3& c);

} // namespace yqlora
