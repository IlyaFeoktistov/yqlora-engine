// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsRagdolls.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/physics/CharacterController.hpp"
#include "yqlora/physics/CollisionIgnores.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/PhysicsLayers.hpp"
#include "yqlora/physics/PhysicsMaterialCache.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Skeleton/Skeleton.h>

#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>

namespace yqlora {

namespace {

// Группы столкновений рэгдоллов - в своей половине чисел: группы цепей тел
// (PhysicsChains) считаются с нуля, а таблица группы различает тела только
// внутри одной группы.
constexpr std::uint32_t kRagdollGroupBase = 1u << 31u;
// Форма тоньше этого не строится.
constexpr float kMinHalfSize = 0.005f;

Node3D* nodeOf(const Ragdoll& ragdoll)
{
    return dynamic_cast<Node3D*>(ragdoll.owner());
}

float averageScale(const Mat4& world)
{
    const Vec3 scale = axisScaleOf(world);

    return (scale.x + scale.y + scale.z) / 3.0f;
}

// Форма части в осях кости, размеры - в масштабе кости в мире.
JPH::RefConst<JPH::Shape> partShape(const RagdollPart& part, float scale, const JPH::PhysicsMaterial* material)
{
    const Vec3 size = part.size * scale;
    JPH::RefConst<JPH::Shape> core;
    switch (part.shape) {
    case RagdollShape::Box:
        core = new JPH::BoxShape(
            toJolt(glm::max(size * 0.5f, Vec3(kMinHalfSize))),
            std::min({size.x, size.y, size.z, JPH::cDefaultConvexRadius * 2.0f}) * 0.5f,
            material
        );
        break;
    case RagdollShape::Sphere: core = new JPH::SphereShape(std::max(size.x * 0.5f, kMinHalfSize), material); break;
    case RagdollShape::Capsule: {
        const float radius = std::max(size.x * 0.5f, kMinHalfSize);
        const float halfLine = size.y * 0.5f - radius;
        core = halfLine > kMinHalfSize ? JPH::RefConst<JPH::Shape>(new JPH::CapsuleShape(halfLine, radius, material))
                                       : JPH::RefConst<JPH::Shape>(new JPH::SphereShape(radius, material));
        break;
    }
    }
    const Quat rotation = glm::quat(glm::radians(part.rotation));

    return new JPH::RotatedTranslatedShape(toJolt(part.center * scale), toJolt(rotation), core);
}

// Части компонента в порядке тел: родитель раньше детей (обход дерева от
// узла рэгдолла), у каждой - номер части с ближайшей костью выше.
struct Ordered {
    std::vector<int> parts;
    std::vector<int> parents;
    std::vector<Node3D*> bones;
};

Ordered orderParts(const Ragdoll& ragdoll, Node3D& root)
{
    Ordered ordered;
    std::map<NodeId, int> byBone;
    const std::vector<RagdollPart>& parts = ragdoll.parts();
    for (std::size_t i = 0; i < parts.size(); ++i) {
        byBone.emplace(parts[i].bone.id, static_cast<int>(i));
    }
    const std::function<void(Node&, int)> walk = [&](Node& node, int parent) {
        int here = parent;
        const auto found = byBone.find(node.id());
        auto* bone = dynamic_cast<Node3D*>(&node);
        if (found != byBone.end() && bone) {
            here = static_cast<int>(ordered.parts.size());
            ordered.parts.push_back(found->second);
            ordered.parents.push_back(parent);
            ordered.bones.push_back(bone);
            byBone.erase(found);
        }
        for (const auto& child : node.children()) {
            walk(*child, here);
        }
    };
    walk(root, -1);

    return ordered;
}

} // namespace

PhysicsRagdolls::PhysicsRagdolls(
    Scene& scene,
    JPH::PhysicsSystem& system,
    PhysicsBodies& bodies,
    PhysicsMaterialCache& materials,
    CollisionIgnores& ignores
)
    : m_scene(scene)
    , m_system(system)
    , m_bodies(bodies)
    , m_materials(materials)
    , m_ignores(ignores)
    , m_resources(scene.services().resources())
{
}

PhysicsRagdolls::~PhysicsRagdolls()
{
    for (auto& [id, entry] : m_ragdolls) {
        destroy(entry);
    }
}

void PhysicsRagdolls::changed(Ragdoll& ragdoll)
{
    Entry& entry = m_ragdolls[ragdoll.id()];
    entry.ragdoll = &ragdoll;
    entry.dirty = true;
}

void PhysicsRagdolls::tuned(Ragdoll& ragdoll)
{
    const auto found = m_ragdolls.find(ragdoll.id());
    if (found != m_ragdolls.end()) {
        found->second.tune = true;
    }
}

void PhysicsRagdolls::left(const Ragdoll& ragdoll)
{
    const auto found = m_ragdolls.find(ragdoll.id());
    if (found == m_ragdolls.end()) {
        return;
    }
    destroy(found->second);
    m_ragdolls.erase(found);
}

void PhysicsRagdolls::build(Entry& entry)
{
    entry.dirty = false;
    const Ragdoll& ragdoll = *entry.ragdoll;
    Node3D& node = *nodeOf(ragdoll);
    const Ordered ordered = orderParts(ragdoll, node);
    entry.layer = node.layer();
    entry.owner = node.id();
    if (ordered.parts.empty()) {
        return;
    }
    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    const JPH::PhysicsMaterial* material = m_materials.material(m_resources, physics.materialFor(ragdoll.material()));
    const PhysicsObjectLayer layer = physicsObjectLayer(node.layer(), true);

    JPH::Ref<JPH::RagdollSettings> settings = new JPH::RagdollSettings;
    settings->mSkeleton = new JPH::Skeleton;
    std::vector<JPH::Mat44> joints;
    std::vector<Pose> poses;
    for (std::size_t i = 0; i < ordered.parts.size(); ++i) {
        const RagdollPart& part = ragdoll.parts()[static_cast<std::size_t>(ordered.parts[i])];
        const Node3D& bone = *ordered.bones[i];
        const Pose pose = poseOf(bone.worldMatrix());
        poses.push_back(pose);
        joints.push_back(JPH::Mat44::sRotationTranslation(toJolt(pose.rotation), toJolt(pose.position)));
        settings->mSkeleton->AddJoint(bone.name(), ordered.parents[i]);

        JPH::RagdollSettings::Part& body = settings->mParts.emplace_back();
        body.SetShape(partShape(part, averageScale(bone.worldMatrix()), material));
        body.mPosition = JPH::RVec3(toJolt(pose.position));
        body.mRotation = toJolt(pose.rotation);
        body.mMotionType = JPH::EMotionType::Dynamic;
        // Режим меняет вид движения тел без перестройки.
        body.mAllowDynamicOrKinematic = true;
        body.mObjectLayer = layer;
        body.mUserData = node.id();
        body.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        body.mMassPropertiesOverride.mMass = std::max(part.mass, kMinRagdollSize);
        if (ordered.parents[i] < 0) {
            continue;
        }
        // Скрепление - в начале кости, ось кручения - ось Y формы части.
        const Vec3 axis = pose.rotation * (glm::quat(glm::radians(part.rotation)) * Vec3(0.0f, 1.0f, 0.0f));
        const Vec3 plane = pose.rotation * (glm::quat(glm::radians(part.rotation)) * Vec3(1.0f, 0.0f, 0.0f));
        auto* joint = new JPH::SwingTwistConstraintSettings;
        joint->mPosition1 = JPH::RVec3(toJolt(pose.position));
        joint->mPosition2 = joint->mPosition1;
        joint->mTwistAxis1 = toJolt(glm::normalize(axis));
        joint->mTwistAxis2 = joint->mTwistAxis1;
        joint->mPlaneAxis1 = toJolt(glm::normalize(plane));
        joint->mPlaneAxis2 = joint->mPlaneAxis1;
        joint->mNormalHalfConeAngle = glm::radians(std::clamp(part.swing, 0.0f, kMaxRagdollAngle));
        joint->mPlaneHalfConeAngle = joint->mNormalHalfConeAngle;
        joint->mTwistMinAngle = -glm::radians(std::clamp(part.twist, 0.0f, kMaxRagdollAngle));
        joint->mTwistMaxAngle = -joint->mTwistMinAngle;
        body.mToParent = joint;
    }
    // Массы соседей выравниваются (лёгкая кисть на тяжёлом плече дрожит),
    // родитель и ребёнок и тела, перекрытые в этой позе, не сталкиваются.
    settings->Stabilize();
    settings->DisableParentChildCollisions(joints.data());
    settings->CalculateBodyIndexToConstraintIndex();
    settings->CalculateConstraintIndexToBodyIdxPair();
    JPH::Ragdoll* created = settings->CreateRagdoll(kRagdollGroupBase + m_nextGroup++, node.id(), &m_system);
    if (!created) {
        log::error("Physics: no room for the bodies of ragdoll '{}', the world is full", node.name());

        return;
    }
    created->AddToPhysicsSystem(JPH::EActivation::Activate);
    entry.body = created;
    entry.parents = ordered.parents;
    entry.partIndex = ordered.parts;
    // Тела в той позе, в какой их строили, кости - прежние: позу анимации
    // запоминает первый follow.
    std::vector<Part> parts;
    for (std::size_t i = 0; i < ordered.parts.size(); ++i) {
        const JPH::BodyID id = created->GetBodyID(static_cast<int>(i));
        m_bodies.addChainLink(id, node.id(), ragdoll.id(), ordered.parts[i]);
        const Node3D& bone = *ordered.bones[i];
        parts.push_back({
            .bone = bone.id(),
            .id = id,
            .previous = poses[i],
            .current = poses[i],
            .animatedPosition = bone.transform().position(),
            .animatedRotation = bone.transform().rotation(),
            .target = poses[i],
        });
    }
    entry.parts = std::move(parts);
    entry.targeted = false;
    // Персонаж, который несёт рэгдолл (контроллер на узле выше), его тел
    // не толкает и о них не спотыкается.
    for (Node* above = node.parent(); above; above = above->parent()) {
        if (above->getComponent<CharacterController>()) {
            m_ignores.addBodyPair(above->id(), node.id());
            entry.ignored.push_back(above->id());
        }
    }
    configure(entry);
}

void PhysicsRagdolls::destroy(Entry& entry)
{
    for (const NodeId character : entry.ignored) {
        m_ignores.removeBodyPair(character, entry.owner);
    }
    entry.ignored.clear();
    if (entry.body) {
        for (const Part& part : entry.parts) {
            m_bodies.removeChainLink(part.id);
        }
        entry.body->RemoveFromPhysicsSystem();
        entry.body = nullptr;
    }
    entry.parts.clear();
}

void PhysicsRagdolls::configure(Entry& entry)
{
    entry.tune = false;
    if (!entry.body) {
        return;
    }
    const Ragdoll& ragdoll = *entry.ragdoll;
    const RagdollMode mode = ragdoll.mode();
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (std::size_t i = 0; i < entry.parts.size(); ++i) {
        const bool root = entry.parents[i] < 0;
        const bool kinematic = mode == RagdollMode::Animated || (mode == RagdollMode::Powered && root);
        const JPH::BodyID id = entry.parts[i].id;
        const JPH::EMotionType type = kinematic ? JPH::EMotionType::Kinematic : JPH::EMotionType::Dynamic;
        if (bodies.GetMotionType(id) != type) {
            bodies.SetMotionType(id, type, JPH::EActivation::Activate);
        }
    }
    // Пружина нулевой жёсткости у Jolt жёсткая: без жёсткости мышц нет.
    const bool working = mode == RagdollMode::Powered && ragdoll.maxTorque() > 0.0f && ragdoll.stiffness() > 0.0f;
    const JPH::SpringSettings spring(JPH::ESpringMode::StiffnessAndDamping, ragdoll.stiffness(), ragdoll.damping());
    for (int c = 0; c < static_cast<int>(entry.body->GetConstraintCount()); ++c) {
        auto& joint = static_cast<JPH::SwingTwistConstraint&>(*entry.body->GetConstraint(c));
        for (JPH::MotorSettings* motor : {&joint.GetSwingMotorSettings(), &joint.GetTwistMotorSettings()}) {
            motor->mSpringSettings = spring;
            motor->SetTorqueLimit(ragdoll.maxTorque());
        }
        const JPH::EMotorState state = working ? JPH::EMotorState::Position : JPH::EMotorState::Off;
        joint.SetSwingMotorState(state);
        joint.SetTwistMotorState(state);
    }
    entry.body->Activate();
}

Pose PhysicsRagdolls::bodyPose(JPH::BodyID id) const
{
    JPH::RVec3 position;
    JPH::Quat rotation;
    m_system.GetBodyInterface().GetPositionAndRotation(id, position, rotation);

    return {fromJolt(position), glm::normalize(fromJolt(rotation))};
}

void PhysicsRagdolls::sync()
{
    for (auto& [id, entry] : m_ragdolls) {
        const Ragdoll& ragdoll = *entry.ragdoll;
        const Node3D* node = nodeOf(ragdoll);
        if (!node || !ragdoll.activeAndEnabled()) {
            destroy(entry);
            continue;
        }
        if (node->getComponent<RigidBody>() && m_warnings.first(id)) {
            log::warn("Physics: node '{}' has a Ragdoll and a RigidBody; they would both move it", node->name());
        }
        if (entry.dirty || entry.layer != node->layer() || (!entry.body && !entry.ragdoll->parts().empty())) {
            destroy(entry);
            build(entry);
            continue;
        }
        if (entry.tune) {
            configure(entry);
        }
    }
}

void PhysicsRagdolls::beforeStep(float stepSeconds)
{
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (auto& [id, entry] : m_ragdolls) {
        if (!entry.body || !entry.targeted) {
            continue;
        }
        const RagdollMode mode = entry.ragdoll->mode();
        if (mode == RagdollMode::Limp) {
            continue;
        }
        for (std::size_t i = 0; i < entry.parts.size(); ++i) {
            const Part& part = entry.parts[i];
            const int parent = entry.parents[i];
            if (mode == RagdollMode::Animated || parent < 0) {
                bodies.MoveKinematic(part.id, toJolt(part.target.position), toJolt(part.target.rotation), stepSeconds);
                continue;
            }
            // Мышца держит поворот тела относительно родителя таким, как в анимации.
            const int constraint = entry.body->GetRagdollSettings()->GetConstraintIndexForBodyIndex(
                static_cast<int>(i)
            );
            if (constraint < 0) {
                continue;
            }
            const Quat relative = glm::inverse(entry.parts[static_cast<std::size_t>(parent)].target.rotation)
                                  * part.target.rotation;
            static_cast<JPH::SwingTwistConstraint&>(*entry.body->GetConstraint(constraint))
                .SetTargetOrientationBS(toJolt(glm::normalize(relative)));
        }
        entry.body->Activate();
    }
}

void PhysicsRagdolls::afterStep()
{
    for (auto& [id, entry] : m_ragdolls) {
        for (Part& part : entry.parts) {
            part.previous = part.current;
            part.current = bodyPose(part.id);
        }
    }
}

void PhysicsRagdolls::follow(float fraction)
{
    for (auto& [id, entry] : m_ragdolls) {
        if (!entry.body) {
            continue;
        }
        // Поза анимации: кость, которую с прошлой записи никто не трогал,
        // стоит в позе тел, и анимация у неё прежняя.
        std::vector<Node3D*> bones;
        for (Part& part : entry.parts) {
            auto* bone = dynamic_cast<Node3D*>(m_scene.find(part.bone));
            bones.push_back(bone);
            if (!bone) {
                continue;
            }
            Transform3D& transform = bone->transform();
            const bool untouched = part.written && transform.position() == part.writtenPosition
                                   && transform.rotation() == part.writtenRotation;
            if (untouched) {
                transform.setPosition(part.animatedPosition);
                transform.setRotation(part.animatedRotation);
            } else {
                part.animatedPosition = transform.position();
                part.animatedRotation = transform.rotation();
            }
        }
        for (std::size_t i = 0; i < entry.parts.size(); ++i) {
            if (bones[i]) {
                entry.parts[i].target = poseOf(bones[i]->worldMatrix());
            }
        }
        entry.targeted = true;
        // В Animated кости остаются в позе анимации: тела идут за ней.
        if (entry.ragdoll->mode() == RagdollMode::Animated || !m_scene.playing()) {
            for (Part& part : entry.parts) {
                part.written = false;
            }
            continue;
        }
        // Родители раньше детей: мировая поза ребёнка считается от уже
        // записанного родителя.
        for (std::size_t i = 0; i < entry.parts.size(); ++i) {
            Node3D* bone = bones[i];
            if (!bone) {
                continue;
            }
            Part& part = entry.parts[i];
            bone->setWorldMatrix(worldWithPose(bone->worldMatrix(), blendPoses(part.previous, part.current, fraction)));
            part.writtenPosition = bone->transform().position();
            part.writtenRotation = bone->transform().rotation();
            part.written = true;
        }
    }
}

void PhysicsRagdolls::wakeAll()
{
    for (auto& [id, entry] : m_ragdolls) {
        if (entry.body) {
            entry.body->Activate();
        }
    }
}

const PhysicsRagdolls::Part* PhysicsRagdolls::partOf(const Ragdoll& ragdoll, int index) const
{
    const auto found = m_ragdolls.find(ragdoll.id());
    if (found == m_ragdolls.end()) {
        return nullptr;
    }
    const Entry& entry = found->second;
    const auto at = std::ranges::find(entry.partIndex, index);
    if (at == entry.partIndex.end()) {
        return nullptr;
    }

    return &entry.parts[static_cast<std::size_t>(at - entry.partIndex.begin())];
}

void PhysicsRagdolls::addImpulse(const Ragdoll& ragdoll, int index, const Vec3& impulse, const Vec3& point)
{
    const Part* part = partOf(ragdoll, index);
    if (!part) {
        return;
    }
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    if (bodies.GetMotionType(part->id) == JPH::EMotionType::Dynamic) {
        bodies.AddImpulse(part->id, toJolt(impulse), JPH::RVec3(toJolt(point)));
    }
}

Vec3 PhysicsRagdolls::partPosition(const Ragdoll& ragdoll, int index) const
{
    const Part* part = partOf(ragdoll, index);

    return part ? fromJolt(m_system.GetBodyInterface().GetCenterOfMassPosition(part->id)) : Vec3(0.0f);
}

Vec3 PhysicsRagdolls::partVelocity(const Ragdoll& ragdoll, int index) const
{
    const Part* part = partOf(ragdoll, index);

    return part ? fromJolt(m_system.GetBodyInterface().GetLinearVelocity(part->id)) : Vec3(0.0f);
}

} // namespace yqlora
