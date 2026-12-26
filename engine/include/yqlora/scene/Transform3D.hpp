#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Component.hpp"

#include <cstdint>

namespace yqlora {

// Положение, поворот и масштаб относительно родителя разом, как их видно в
// инспекторе: поворот углами Эйлера в градусах.
struct TransformValues {
    Vec3 position{0.0f};
    Vec3 rotationDegrees{0.0f};
    Vec3 scale{1.0f};

    bool operator==(const TransformValues&) const = default;
};

// Положение, поворот и масштаб узла Node3D относительно родителя.
// Встроенный компонент: создаётся вместе с Node3D и снять его нельзя.
// Мировую матрицу из него собирает узел, сам Transform про дерево не знает.
//
// Система координат правая: +X вправо, +Y вверх, взгляд вдоль -Z.
class YQLORA_API Transform3D final : public Component {
public:
    YQLORA_TYPE(Transform3D, Component)

    const Vec3& position() const
    {
        return m_position;
    }

    const Quat& rotation() const
    {
        return m_rotation;
    }

    const Vec3& scale() const
    {
        return m_scale;
    }

    void setPosition(const Vec3& position);
    void setRotation(const Quat& rotation);

    // Поворот кватернионом x, y, z, w одним числовым значением: так его
    // анимирует дорожка кости (анимации моделей), не проходя через углы
    // Эйлера. В инспекторе его нет, в файл он не пишется: там rotation.
    Vec4 quaternion() const
    {
        return {m_rotation.x, m_rotation.y, m_rotation.z, m_rotation.w};
    }

    void setQuaternion(const Vec4& rotation)
    {
        setRotation(Quat(rotation.w, rotation.x, rotation.y, rotation.z));
    }
    void setScale(const Vec3& scale);

    // Углы Эйлера в градусах (pitch по X, yaw по Y, roll по Z).
    // Возвращаются ровно такими, как заданы: из кватерниона углы восстанавливаются
    // неоднозначно (yaw 100 градусов превращается в (180, 80, 180)), и поле в инспекторе прыгало бы.
    // После setRotation/lookAt углы вычисляются из кватерниона.
    void setRotationDegrees(const Vec3& eulerDegrees);
    const Vec3& rotationDegrees() const
    {
        return m_rotationDegrees;
    }

    TransformValues values() const
    {
        return {m_position, m_rotationDegrees, m_scale};
    }

    void setValues(const TransformValues& values);

    // Поворачивает так, чтобы -Z смотрел на target (в координатах родителя).
    void lookAt(const Vec3& target, const Vec3& up = math::kWorldUp);

    // Матрица T * R * S в пространстве родителя.
    Mat4 matrix() const;

    // Отмечает скачок: узел перенесён, а не сдвинут (телепорт, возрождение,
    // склейка камеры), и в кадре после него нет смаза движения - векторы
    // движения и сглаживание считают, что узел стоял. Положение ставится
    // как обычно, до или после.
    void markTeleported()
    {
        ++m_teleports;
    }

    // Положение и поворот скачком: setPosition, setRotation и markTeleported.
    void teleport(const Vec3& position, const Quat& rotation);

    // Сколько раз узел переносили скачком (markTeleported).
    std::uint64_t teleports() const
    {
        return m_teleports;
    }

    // Растёт с каждым изменением значений: по ней подсистемы узнают, что
    // узел сдвинулся относительно своего родителя, не сравнивая матрицы.
    std::uint64_t revision() const
    {
        return m_revision;
    }

private:
    friend class Node3D;
    Transform3D() = default;

    // Значения изменились: мировая матрица узла и его ветки устарела.
    void touch();

    // Поворот ставится кватернионом как есть, а углы - только для показа:
    // через углы поворот у их вырожденных значений (90 градусов по Y)
    // терял бы точность.
    void setExact(const Vec3& position, const Quat& rotation, const Vec3& rotationDegrees, const Vec3& scale);

    Vec3 m_position{0.0f};
    Quat m_rotation{1.0f, 0.0f, 0.0f, 0.0f};
    Vec3 m_rotationDegrees{0.0f};
    Vec3 m_scale{1.0f};
    std::uint64_t m_revision = 0;
    std::uint64_t m_teleports = 0;
};

} // namespace yqlora
