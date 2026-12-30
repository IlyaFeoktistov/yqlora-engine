#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/terrain/TerrainConstants.hpp"

#include <vector>

namespace yqlora {

class Collider;

// Номер звена у стороны, которая не звено цепи тел (PhysicsChain).
inline constexpr int kNoLink = -1;
// Номер экземпляра у стороны, которая не экземпляр растительности (Foliage).
inline constexpr int kNoInstance = -1;

// Столкновение одного коллайдера тела с коллайдером другого тела: запись
// событий RigidBody::onCollisionEnter, onCollisionStay и onCollisionExit.
// Всё - с точки зрения тела, которое получает событие.
struct Collision {
    // Узел другого тела (с RigidBody или с коллайдерами без него).
    NodeRef other;
    // Свой коллайдер (тело собирают и коллайдеры потомков) и коллайдер
    // другого; у звена цепи тел коллайдера нет.
    ComponentRef<Collider> collider;
    ComponentRef<Collider> otherCollider;
    // Своё звено и звено другого, если сторона - цепь тел; иначе kNoLink.
    int link = kNoLink;
    int otherLink = kNoLink;
    // Экземпляр растительности другого, если другой - Foliage (дерево,
    // в которое врезались); иначе kNoInstance.
    int otherInstance = kNoInstance;
    // Точки контакта в мире; у выхода - пусто.
    std::vector<Vec3> points;
    // Единичная нормаль контакта: куда другое тело толкает это.
    Vec3 normal{0.0f};
    // Скорость этого тела относительно другого в точке контакта, м/с.
    Vec3 relativeVelocity{0.0f};
    // Импульс удара, Н*с: (1 + e) на скорость сближения по нормали и
    // приведённую массу пары, без вращения; у тела без массы (неподвижного,
    // кинематического) масса бесконечна. Для силы удара в звуке и уроне; у
    // продолжения и выхода - 0.
    float impulse = 0.0f;
    // Слой ландшафта другого в первой точке контакта (из чего земля, на
    // которую упали); kNoTerrainLayer - другой не ландшафт.
    int otherTerrainLayer = kNoTerrainLayer;

    bool operator==(const Collision&) const = default;
};

} // namespace yqlora

YQLORA_RECORD(
    yqlora::Collision,
    field("other", &yqlora::Collision::other),
    field("collider", &yqlora::Collision::collider),
    field("otherCollider", &yqlora::Collision::otherCollider),
    field("link", &yqlora::Collision::link),
    field("otherLink", &yqlora::Collision::otherLink),
    field("otherInstance", &yqlora::Collision::otherInstance),
    field("points", &yqlora::Collision::points),
    field("normal", &yqlora::Collision::normal),
    field("relativeVelocity", &yqlora::Collision::relativeVelocity),
    field("impulse", &yqlora::Collision::impulse),
    field("otherTerrainLayer", &yqlora::Collision::otherTerrainLayer)
)
