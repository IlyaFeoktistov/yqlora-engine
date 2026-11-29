#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <optional>

namespace yqlora {

// Положение и поворот в мире без масштаба: поза тела физики, камеры.
struct Pose {
    Vec3 position{0.0f};
    Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};

    bool operator==(const Pose&) const = default;
};

// Положение и поворот из мировой матрицы узла: масштаб и наклон отброшены.
// Одна и та же матрица всегда даёт одно и то же, поэтому сравнение с
// запомненным точное.
YQLORA_API Pose poseOf(const Mat4& world);

// Масштаб осей матрицы: длины её столбцов.
YQLORA_API Vec3 axisScaleOf(const Mat4& world);

// Мировая матрица с положением и поворотом pose и масштабом осей из world.
YQLORA_API Mat4 worldWithPose(const Mat4& world, const Pose& pose);

// Поворот, при котором взгляд (ось -Z) идёт вдоль direction, а верх (+Y) -
// как можно ближе к up; взгляд вдоль up берёт верхом мировую ось -Z.
// nullopt - направление нулевое.
YQLORA_API std::optional<Quat> lookRotation(const Vec3& direction, const Vec3& up = math::kWorldUp);

// Поворот по горизонтали и наклон в градусах, как у обзора камер и
// поворота персонажа: yaw - вокруг вертикали мира, 0 - взгляд вдоль -Z,
// плюс - вправо; pitch - плюс вверх.
YQLORA_API Quat lookRotationOf(float yawDegrees, float pitchDegrees);
// yaw, при котором взгляд по плану идёт вдоль direction; вертикальное
// направление даёт 0.
YQLORA_API float yawDegreesOf(const Vec3& direction);
// pitch для единичного направления.
YQLORA_API float pitchDegreesOf(const Vec3& direction);

// Между a и b на долю t (0 - a, 1 - b): положение по прямой, поворот по дуге.
YQLORA_API Pose blendPoses(const Pose& a, const Pose& b, float t);

} // namespace yqlora
