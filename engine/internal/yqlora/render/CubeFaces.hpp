#pragma once

#include "yqlora/math/Math.hpp"

#include <array>

namespace yqlora {

// Грани куба вокруг точки: куда смотрит грань и её верх, в порядке +X, -X,
// +Y, -Y, +Z, -Z, как во всех API. Шейдеры выбирают грань по наибольшей оси
// в том же порядке. Ими смотрят тени точечных источников и пробы GI.
struct CubeFace {
    Vec3 forward;
    Vec3 up;
};

inline constexpr int kCubeFaceCount = 6;
inline constexpr float kCubeFaceFovDegrees = 90.0f;

inline const std::array<CubeFace, kCubeFaceCount> kCubeFaces{{
    {{1.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}},
    {{-1.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
    {{0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}},
    {{0.0f, 0.0f, 1.0f}, {0.0f, -1.0f, 0.0f}},
    {{0.0f, 0.0f, -1.0f}, {0.0f, -1.0f, 0.0f}},
}};

// Матрица вида грани face куба вокруг position.
inline Mat4 cubeFaceView(const Vec3& position, int face)
{
    const CubeFace& cube = kCubeFaces[static_cast<std::size_t>(face)];

    return glm::lookAt(position, position + cube.forward, cube.up);
}

} // namespace yqlora
