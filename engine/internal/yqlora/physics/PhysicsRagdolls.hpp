#pragma once

// Только для кода движка, который включает Jolt (Jolt.h - раньше этого файла).

#include "yqlora/animation/Ragdoll.hpp"
#include "yqlora/core/WarnOnce.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/ObjectId.hpp"

#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Ragdoll/Ragdoll.h>

#include <map>
#include <vector>

namespace JPH {

class PhysicsSystem;

} // namespace JPH

namespace yqlora {

class CollisionIgnores;
class Node3D;
class PhysicsBodies;
class PhysicsMaterialCache;
class ResourceCache;
class Scene;

// Рэгдоллы мира сцены (Ragdoll): у каждого - Ragdoll Jolt, тело на часть
// и скрепления качания и кручения с родителем. Тело части стоит там же,
// где её кость (без масштаба), форма сдвинута внутри тела. Тела видят
// запросы и касания как тело узла рэгдолла с номером части
// (PhysicsBodies::addChainLink). Устройство - docs/architecture/animation.md,
// раздел "Рэгдоллы".
class PhysicsRagdolls {
public:
    PhysicsRagdolls(
        Scene& scene,
        JPH::PhysicsSystem& system,
        PhysicsBodies& bodies,
        PhysicsMaterialCache& materials,
        CollisionIgnores& ignores
    );
    ~PhysicsRagdolls();

    PhysicsRagdolls(const PhysicsRagdolls&) = delete;
    PhysicsRagdolls& operator=(const PhysicsRagdolls&) = delete;

    // Рэгдолл вошёл в сцену или его тела нужно построить заново.
    void changed(Ragdoll& ragdoll);
    // Режим или мышцы изменились.
    void tuned(Ragdoll& ragdoll);
    void left(const Ragdoll& ragdoll);

    // Строит и перестраивает тела (участие в игре, слой, части), применяет
    // режим и мышцы.
    void sync();
    // Перед шагом: тела к позе анимации - кинематические целью шага,
    // динамические - мышцами.
    void beforeStep(float stepSeconds);
    // После шага: позы тел.
    void afterStep();
    // После анимации и IK (RagdollSystem): запоминает позу анимации для
    // следующего шага и пишет в кости позы тел между двумя последними
    // шагами (fraction - доля шага).
    void follow(float fraction);
    // Будит тела: сменились значения материалов.
    void wakeAll();

    void addImpulse(const Ragdoll& ragdoll, int index, const Vec3& impulse, const Vec3& point);
    Vec3 partPosition(const Ragdoll& ragdoll, int index) const;
    Vec3 partVelocity(const Ragdoll& ragdoll, int index) const;

private:
    struct Part {
        NodeId bone = 0;
        JPH::BodyID id;
        Pose previous;
        Pose current;
        // Поза кости от анимации: местное положение и поворот, которые ей
        // дали не тела, и мировая поза из них - цель шага.
        Vec3 animatedPosition{0.0f};
        Quat animatedRotation{1.0f, 0.0f, 0.0f, 0.0f};
        Pose target;
        // Что тела записали в кость: если с тех пор её не меняли, поза
        // анимации - прежняя animated.
        Vec3 writtenPosition{0.0f};
        Quat writtenRotation{1.0f, 0.0f, 0.0f, 0.0f};
        bool written = false;
    };

    struct Entry {
        Ragdoll* ragdoll = nullptr;
        // Узел рэгдолла, с которым построены тела.
        NodeId owner = 0;
        JPH::Ref<JPH::Ragdoll> body;
        // Части в порядке тел Jolt (родитель раньше детей) и номер части
        // компонента у каждой.
        std::vector<Part> parts;
        std::vector<int> partIndex;
        // Родитель тела по номерам тел; -1 - корень.
        std::vector<int> parents;
        // Узлы персонажей выше, с которыми тела не сталкиваются.
        std::vector<NodeId> ignored;
        int layer = 0;
        bool dirty = true;
        bool tune = false;
        // Цель шага взята из анимации хотя бы раз.
        bool targeted = false;
    };

    void build(Entry& entry);
    void destroy(Entry& entry);
    void configure(Entry& entry);
    Pose bodyPose(JPH::BodyID id) const;
    // Тело части index компонента; nullptr - нет.
    const Part* partOf(const Ragdoll& ragdoll, int index) const;

    Scene& m_scene;
    JPH::PhysicsSystem& m_system;
    PhysicsBodies& m_bodies;
    PhysicsMaterialCache& m_materials;
    CollisionIgnores& m_ignores;
    ResourceCache& m_resources;
    // По ID компонентов: тела строятся в устойчивом порядке.
    std::map<ComponentId, Entry> m_ragdolls;
    // Группа столкновений следующего рэгдолла.
    std::uint32_t m_nextGroup = 0;
    WarnOnce m_warnings;
};

} // namespace yqlora
