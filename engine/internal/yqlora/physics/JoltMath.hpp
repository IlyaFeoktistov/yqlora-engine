#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/math/Math.hpp"

#include <Jolt/Math/Mat44.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

namespace yqlora {

inline JPH::Vec3 toJolt(const Vec3& value)
{
    return {value.x, value.y, value.z};
}

inline Vec3 fromJolt(JPH::Vec3Arg value)
{
    return {value.GetX(), value.GetY(), value.GetZ()};
}

// glm хранит кватернион как (w, x, y, z), Jolt - как (x, y, z, w).
inline JPH::Quat toJolt(const Quat& value)
{
    return {value.x, value.y, value.z, value.w};
}

inline Quat fromJolt(JPH::QuatArg value)
{
    return {value.GetW(), value.GetX(), value.GetY(), value.GetZ()};
}

// Обе матрицы хранятся по столбцам.
inline JPH::Mat44 toJolt(const Mat4& value)
{
    return {
        JPH::Vec4(value[0].x, value[0].y, value[0].z, value[0].w),
        JPH::Vec4(value[1].x, value[1].y, value[1].z, value[1].w),
        JPH::Vec4(value[2].x, value[2].y, value[2].z, value[2].w),
        JPH::Vec4(value[3].x, value[3].y, value[3].z, value[3].w),
    };
}

} // namespace yqlora
