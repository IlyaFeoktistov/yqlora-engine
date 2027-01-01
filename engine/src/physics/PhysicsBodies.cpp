// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsBodies.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/physics/JoltMaterials.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/JoltShapes.hpp"
#include "yqlora/physics/MeshShapeCache.hpp"
#include "yqlora/physics/PhysicsLayers.hpp"
#include "yqlora/physics/PhysicsMaterialCache.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/RigidBody.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/scene/Transform3D.hpp"
#include "yqlora/terrain/Terrain.hpp"
#include "yqlora/terrain/TerrainCollider.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/terrain/TerrainLayerData.hpp"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

#include <algorithm>
#include <array>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

namespace yqlora {

namespace {

// Инерция тела без коллайдеров: как у шара такого радиуса, м.
constexpr float kBareBodyRadius = 0.5f;
// Момент инерции сплошного шара: 2/5 m r^2.
constexpr float kSolidSphereInertia = 0.4f;

// Масштаб узла тела берётся из длин столбцов мировой матрицы, а у
// вращающегося тела они плавают в последних знаках: такая разница - не
// новый масштаб, иначе тело перестраивалось бы каждый шаг.
constexpr float kScaleTolerance = 1e-4f;

bool sameScale(const Vec3& a, const Vec3& b)
{
    const Vec3 difference = glm::abs(a - b);
    const Vec3 allowed = kScaleTolerance * glm::max(glm::abs(b), Vec3(1.0f));

    return glm::all(glm::lessThanEqual(difference, allowed));
}

const RigidBody* activeBodyOn(const Node& node)
{
    const RigidBody* body = node.getComponent<RigidBody>();

    return body && body->activeAndEnabled() ? body : nullptr;
}

JPH::EMotionType joltMotion(BodyMotion motion)
{
    switch (motion) {
    case BodyMotion::Static: return JPH::EMotionType::Static;
    case BodyMotion::Kinematic: return JPH::EMotionType::Kinematic;
    case BodyMotion::Dynamic: return JPH::EMotionType::Dynamic;
    }

    return JPH::EMotionType::Static;
}

// Оси, которые тело может менять: все, кроме запрещённых.
JPH::EAllowedDOFs allowedDofs(const RigidBody& body)
{
    using Dofs = std::underlying_type_t<JPH::EAllowedDOFs>;
    const auto bit = [](JPH::EAllowedDOFs dof) {
        return static_cast<Dofs>(dof);
    };
    auto allowed = bit(JPH::EAllowedDOFs::All);
    const AxisLocks& position = body.lockPosition();
    const AxisLocks& rotation = body.lockRotation();
    const std::pair<bool, JPH::EAllowedDOFs> locks[] = {
        {position.x, JPH::EAllowedDOFs::TranslationX},
        {position.y, JPH::EAllowedDOFs::TranslationY},
        {position.z, JPH::EAllowedDOFs::TranslationZ},
        {rotation.x, JPH::EAllowedDOFs::RotationX},
        {rotation.y, JPH::EAllowedDOFs::RotationY},
        {rotation.z, JPH::EAllowedDOFs::RotationZ},
    };
    for (const auto& [locked, dof] : locks) {
        if (locked) {
            allowed = static_cast<Dofs>(allowed & ~bit(dof));
        }
    }

    return static_cast<JPH::EAllowedDOFs>(allowed);
}

// Мировое положение датчика: положение тела и сдвиг коллайдера от него.
Pose sensorPose(const Pose& body, const Pose& offset)
{
    return {body.position + body.rotation * offset.position, body.rotation * offset.rotation};
}

int depthOf(const Node& node)
{
    int depth = 0;
    for (const Node* parent = node.parent(); parent; parent = parent->parent()) {
        ++depth;
    }

    return depth;
}

// Коллайдеры тела хозяина owner в порядке дерева: своего узла и, если у
// хозяина RigidBody, потомков до следующего узла со своим RigidBody.
void forEachBodyCollider(
    const Node& owner,
    bool withDescendants,
    const std::function<void(const Collider&, const Node&)>& visit
)
{
    const std::function<void(const Node&)> walk = [&](const Node& node) {
        for (const auto& component : node.components()) {
            const auto* collider = dynamic_cast<const Collider*>(component.get());
            if (collider && collider->activeAndEnabled()) {
                visit(*collider, node);
            }
        }
        if (!withDescendants) {
            return;
        }
        for (const auto& child : node.children()) {
            if (!activeBodyOn(*child)) {
                walk(*child);
            }
        }
    };
    walk(owner);
}

} // namespace

PhysicsBodies::PhysicsBodies(
    Scene& scene,
    JPH::BodyInterface& bodies,
    MeshShapeCache& meshShapes,
    PhysicsMaterialCache& materials
)
    : m_scene(scene)
    , m_interface(bodies)
    , m_meshShapes(meshShapes)
    , m_materials(materials)
    , m_resources(scene.services().resources())
    , m_defaultMaterial(physicsSettingsOf(scene.services()).materialFor({}))
{
}

PhysicsBodies::~PhysicsBodies()
{
    for (const auto& [owner, body] : m_bodies) {
        destroy(body);
    }
}

void PhysicsBodies::branchChanged(const Node& node)
{
    m_dirtyBranches.push_back(node.id());
}

void PhysicsBodies::colliderLeft(const Collider& collider)
{
    if (const auto it = m_colliderOwners.find(collider.id()); it != m_colliderOwners.end()) {
        m_dirtyOwners.insert(it->second);
        m_colliderOwners.erase(it);
    }
}

void PhysicsBodies::rigidBodyLeft(const RigidBody& body)
{
    if (body.owner()) {
        m_dirtyOwners.insert(body.owner()->id());
        m_dirtyBranches.push_back(body.owner()->id());
    }
}

NodeId PhysicsBodies::ownerOf(const Node& node) const
{
    for (const Node* current = &node; current; current = current->parent()) {
        if (activeBodyOn(*current)) {
            return current->id();
        }
    }

    return node.id();
}

std::vector<std::uint64_t> PhysicsBodies::childRevisionsOf(const Node& owner) const
{
    std::vector<std::uint64_t> revisions;
    forEachBodyCollider(owner, true, [&](const Collider& /*collider*/, const Node& node) {
        for (const Node* current = &node; current && current != &owner; current = current->parent()) {
            if (const auto* node3D = dynamic_cast<const Node3D*>(current)) {
                revisions.push_back(node3D->transform().revision());
            }
        }
    });

    return revisions;
}

void PhysicsBodies::flush()
{
    for (const NodeId branch : std::exchange(m_dirtyBranches, {})) {
        const Node* root = m_scene.find(branch);
        if (!root) {
            continue;
        }
        const std::function<void(const Node&)> walk = [&](const Node& node) {
            if (node.getComponent<RigidBody>()) {
                m_dirtyOwners.insert(node.id());
            }
            for (const auto& component : node.components()) {
                const auto* collider = dynamic_cast<const Collider*>(component.get());
                if (!collider) {
                    continue;
                }
                if (const auto it = m_colliderOwners.find(collider->id()); it != m_colliderOwners.end()) {
                    m_dirtyOwners.insert(it->second);
                    m_colliderOwners.erase(it);
                }
                if (collider->activeAndEnabled()) {
                    const NodeId owner = ownerOf(node);
                    m_colliderOwners[collider->id()] = owner;
                    m_dirtyOwners.insert(owner);
                }
            }
            for (const auto& child : node.children()) {
                walk(*child);
            }
        };
        walk(*root);
    }
    // Материалы коллайдеров без своего - в фигурах, поэтому новый материал
    // по умолчанию перестраивает тела.
    const ResourceId defaultMaterial = physicsSettingsOf(m_scene.services()).materialFor({});
    if (defaultMaterial != m_defaultMaterial) {
        m_defaultMaterial = defaultMaterial;
        for (const auto& [owner, body] : m_bodies) {
            m_dirtyOwners.insert(owner);
        }
    }
    // Форма другая: дочерний коллайдер сдвинули относительно узла тела,
    // сменился масштаб узла тела, перевыгрузили меш.
    for (auto& [owner, body] : m_bodies) {
        if (m_dirtyOwners.contains(owner)) {
            continue;
        }
        const auto* node = dynamic_cast<const Node3D*>(m_scene.find(owner));
        if (!node) {
            continue;
        }
        const bool moved = !body.childRevisions.empty() && childRevisionsOf(*node) != body.childRevisions;
        const bool scaled = !sameScale(axisScaleOf(node->worldMatrix()), body.scale);
        const bool reloaded = std::ranges::any_of(body.meshRevisions, [&](const MeshUse& use) {
            const Collider* collider = m_scene.find(use.collider);
            const ColliderShape shape = collider ? collider->shape() : ColliderShape{};
            const auto* mesh = std::get_if<MeshShape>(&shape);

            return !mesh || mesh->mesh != use.mesh || MeshShapeCache::revisionOf(m_resources, use.mesh) != use.revision;
        });
        const bool terrainChanged = std::ranges::any_of(body.terrains, [&](TerrainUse& use) {
            return !catchUpTerrain(body, use);
        });
        if (moved || scaled || reloaded || terrainChanged) {
            m_dirtyOwners.insert(owner);
        }
    }
    if (m_dirtyOwners.empty()) {
        return;
    }
    for (const NodeId owner : std::exchange(m_dirtyOwners, {})) {
        rebuild(owner);
    }
    sortByDepth();
}

std::vector<const JPH::PhysicsMaterial*> PhysicsBodies::terrainMaterials(
    const TerrainData& data,
    const Collider& collider
)
{
    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    std::vector<const JPH::PhysicsMaterial*> materials;
    for (const Ref<TerrainLayerData>& layer : data.settings.layers) {
        const Ref<PhysicsMaterialData> material = terrainLayerMaterial(m_resources, layer, collider);
        materials.push_back(m_materials.material(m_resources, physics.materialFor(material)));
    }

    return materials;
}

bool PhysicsBodies::catchUpTerrain(const Body& body, TerrainUse& use)
{
    const Terrain* terrain = m_scene.find(use.terrain);
    const Collider* collider = m_scene.find(use.collider);
    const TerrainData* data = terrain ? terrain->terrainData() : nullptr;
    if (!data || !collider || terrain->dataRevision() != use.resource
        || terrainMaterials(*data, *collider) != use.materials) {
        return false;
    }
    const std::uint64_t revision = terrain->edits().revision();
    if (revision == use.edits) {
        return true;
    }
    const std::optional<std::vector<TerrainEdit>> edits = terrain->edits().since(use.edits);
    if (!edits || body.id.IsInvalid()) {
        return false;
    }
    const JPH::Vec3 centerOfMass = m_interface.GetCenterOfMassPosition(body.id);
    const auto* node = static_cast<const Node3D*>(terrain->owner());
    const Pose pose = poseOf(node->worldMatrix());
    const JPH::Mat44 toWorld = JPH::Mat44::sRotationTranslation(toJolt(pose.rotation), toJolt(pose.position));
    for (const TerrainEdit& edit : *edits) {
        if (edit.map == TerrainMapKind::Details) {
            continue;
        }
        updateJoltTerrainShape(*use.shape, *data, edit);
        m_interface.ActivateBodiesInAABox(
            terrainEditBox(*data, use.scale, edit).Transformed(toWorld),
            JPH::BroadPhaseLayerFilter(),
            JPH::ObjectLayerFilter()
        );
    }
    m_interface.NotifyShapeChanged(body.id, centerOfMass, false, JPH::EActivation::DontActivate);
    use.edits = revision;

    return true;
}

void PhysicsBodies::remove(NodeId owner)
{
    const auto it = m_bodies.find(owner);
    if (it == m_bodies.end()) {
        return;
    }
    destroy(it->second);
    m_bodies.erase(it);
}

int PhysicsBodies::addBodyRemovedListener(std::function<void(JPH::BodyID)> listener)
{
    const int handle = m_nextBodyRemovedListener++;
    m_bodyRemoved.emplace_back(handle, std::move(listener));

    return handle;
}

void PhysicsBodies::removeBodyRemovedListener(int handle)
{
    std::erase_if(m_bodyRemoved, [handle](const auto& entry) {
        return entry.first == handle;
    });
}

void PhysicsBodies::notifyBodyRemoved(JPH::BodyID id)
{
    for (const auto& [handle, listener] : m_bodyRemoved) {
        listener(id);
    }
}

void PhysicsBodies::destroyJoltBody(JPH::BodyID id)
{
    notifyBodyRemoved(id);
    m_byJoltId.erase(id.GetIndexAndSequenceNumber());
    m_interface.RemoveBody(id);
    m_interface.DestroyBody(id);
}

void PhysicsBodies::destroy(const Body& body)
{
    if (body.motion == JPH::EMotionType::Static && !body.id.IsInvalid()) {
        ++m_staticRevision;
    }
    for (const BodyPart& part : body.parts) {
        m_colliderBodies.erase(part.collider);
    }
    if (!body.id.IsInvalid()) {
        destroyJoltBody(body.id);
    }
    for (const Sensor& sensor : body.sensors) {
        m_colliderBodies.erase(sensor.part.collider);
        destroyJoltBody(sensor.id);
    }
}

void PhysicsBodies::rebuild(NodeId owner)
{
    Node* node = m_scene.find(owner);
    auto* node3D = dynamic_cast<Node3D*>(node);
    const RigidBody* rigidBody = node ? activeBodyOn(*node) : nullptr;
    // Коллайдеры узла без своего RigidBody принадлежат телу выше, если оно есть.
    const bool ownsColliders = node3D && (rigidBody || ownerOf(*node) == owner);
    if (!ownsColliders) {
        remove(owner);

        return;
    }

    JPH::EMotionType motion = rigidBody ? joltMotion(rigidBody->motion()) : JPH::EMotionType::Static;
    JPH::EAllowedDOFs allowed = rigidBody ? allowedDofs(*rigidBody) : JPH::EAllowedDOFs::All;
    if (motion == JPH::EMotionType::Dynamic && allowed == JPH::EAllowedDOFs::None) {
        if (m_warnings.first(owner)) {
            log::warn("Physics: body '{}' has every axis locked and stays static", node->name());
        }
        motion = JPH::EMotionType::Static;
        allowed = JPH::EAllowedDOFs::All;
    }

    const Mat4 ownerWorld = node3D->worldMatrix();
    const Pose pose = poseOf(ownerWorld);
    CollectedShapes collected = collectShapes(*node3D, owner, pose, motion, rigidBody != nullptr);
    const bool solid = rigidBody || !collected.shapes.empty();
    if (!solid && collected.triggers.empty()) {
        remove(owner);

        return;
    }

    // Тело делается заново, а скорость переходит к новому. Новое не спит:
    // изменённая форма могла упереться в соседей.
    JPH::Vec3 linearVelocity = JPH::Vec3::sZero();
    JPH::Vec3 angularVelocity = JPH::Vec3::sZero();
    bool existed = false;
    if (const auto it = m_bodies.find(owner); it != m_bodies.end()) {
        if (!it->second.id.IsInvalid()) {
            linearVelocity = m_interface.GetLinearVelocity(it->second.id);
            angularVelocity = m_interface.GetAngularVelocity(it->second.id);
        }
        existed = true;
        remove(owner);
    }

    Body body{
        .id = {},
        .motion = solid ? motion : JPH::EMotionType::Static,
        .interpolation = rigidBody && rigidBody->interpolation(),
        .depth = depthOf(*node),
        .remembered = pose,
        .previous = pose,
        .current = pose,
        .lastTarget = pose,
        .childRevisions = rigidBody ? childRevisionsOf(*node) : std::vector<std::uint64_t>{},
        .scale = axisScaleOf(ownerWorld),
        .meshRevisions = std::move(collected.meshes),
        .terrains = std::move(collected.terrains),
    };
    const MeshShapeSource meshSource = [&](ResourceId mesh, bool convex, const JPH::PhysicsMaterial* material) {
        return m_meshShapes.shape(m_resources, mesh, convex, material);
    };
    if (solid) {
        const bool asleep = !existed && rigidBody && rigidBody->startAsleep();
        if (!addSolid(*node, owner, rigidBody, allowed, asleep, collected, meshSource, body)) {
            return;
        }
        if (motion == JPH::EMotionType::Dynamic) {
            m_interface.SetLinearAndAngularVelocity(body.id, linearVelocity, angularVelocity);
        }
    }
    for (PendingSensor& trigger : collected.triggers) {
        addSensor(*node, owner, pose, trigger, meshSource, body);
    }
    m_bodies[owner] = std::move(body);
}

PhysicsBodies::CollectedShapes PhysicsBodies::collectShapes(
    const Node3D& node,
    NodeId owner,
    const Pose& pose,
    JPH::EMotionType motion,
    bool withDescendants
)
{
    // Фигуры - в осях тела без масштаба: масштаб узлов уходит в их размеры.
    const Mat4 toBody = glm::inverse(glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation));
    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    CollectedShapes collected;
    forEachBodyCollider(node, withDescendants, [&](const Collider& collider, const Node& colliderNode) {
        const Mat4 local = toBody * static_cast<const Node3D&>(colliderNode).worldMatrix()
                           * glm::translate(Mat4(1.0f), collider.center()) * glm::mat4_cast(collider.rotation());
        const Pose place = poseOf(local);
        const Vec3 scale = axisScaleOf(local);
        if (const std::string_view problem = collider.shapeProblem();
            !problem.empty() && m_warnings.first(collider.id())) {
            log::warn("Physics: {} on '{}' {}", collider.typeName(), colliderNode.name(), problem);
        }
        ColliderShape shape = collider.shape();
        PlacedShape placed{
            .shape = {},
            .part = static_cast<std::uint32_t>(collected.parts.size()),
            .material = m_materials.material(m_resources, physics.materialFor(collider.material())),
            .position = place.position,
            .rotation = place.rotation,
            .scale = Vec3(1.0f),
        };
        if (std::holds_alternative<HeightFieldShape>(shape)) {
            const auto* terrain = colliderNode.getComponent<Terrain>();
            const TerrainData* data = terrain ? terrain->terrainData() : nullptr;
            if (!data) {
                return;
            }
            if (motion == JPH::EMotionType::Dynamic && !collider.isTrigger()) {
                if (m_warnings.first(collider.id())) {
                    log::warn(
                        "Physics: a terrain collider on '{}' cannot move with a dynamic body",
                        colliderNode.name()
                    );
                }

                return;
            }
            TerrainUse use{
                .collider = {{colliderNode.id()}, collider.id()},
                .terrain = {{colliderNode.id()}, terrain->id()},
                .shape = {},
                .resource = terrain->dataRevision(),
                .edits = terrain->edits().revision(),
                .materials = terrainMaterials(*data, collider),
                .scale = scale,
            };
            use.shape = joltTerrainShape(*data, scale, use.materials, placed.material);
            if (!use.shape) {
                return;
            }
            placed.prebuilt = use.shape;
            collected.terrains.push_back(std::move(use));
        } else if (auto* mesh = std::get_if<MeshShape>(&shape)) {
            // Треугольники Jolt сталкивает только у неподвижных и кинематических
            // тел; датчик триггера - кинематический.
            if (!mesh->convex && motion == JPH::EMotionType::Dynamic && !collider.isTrigger()) {
                if (m_warnings.first(collider.id())) {
                    log::warn(
                        "Physics: a mesh collider on '{}' moves with a dynamic body, its convex hull is used",
                        colliderNode.name()
                    );
                }
                mesh->convex = true;
            }
            collected.meshes.push_back({
                .collider = {{colliderNode.id()}, collider.id()},
                .mesh = mesh->mesh,
                .revision = MeshShapeCache::revisionOf(m_resources, mesh->mesh),
            });
            placed.scale = scale;
        } else {
            bool uniformLost = false;
            shape = scaledShape(shape, scale, uniformLost);
            if (uniformLost && m_warnings.first(collider.id())) {
                log::warn(
                    "Physics: collider '{}' on '{}' cannot follow a non-uniform scale, it takes the largest axis",
                    collider.typeName(),
                    colliderNode.name()
                );
            }
        }
        placed.shape = shape;
        m_colliderOwners[collider.id()] = owner;
        if (collider.isTrigger()) {
            // Датчик стоит на месте коллайдера сам, его фигура - в начале осей.
            const Pose offset{placed.position, placed.rotation};
            placed.position = Vec3(0.0f);
            placed.rotation = Quat(1.0f, 0.0f, 0.0f, 0.0f);
            collected.triggers.push_back({
                .placed = std::move(placed),
                .part = {collider.id(), colliderNode.id()},
                .offset = offset,
                .detectStatic = collider.detectStatic(),
            });

            return;
        }
        collected.parts.push_back({collider.id(), colliderNode.id()});
        collected.shapes.push_back(std::move(placed));
    });

    return collected;
}

bool PhysicsBodies::addSolid(
    const Node& node,
    NodeId owner,
    const RigidBody* rigidBody,
    JPH::EAllowedDOFs allowed,
    bool asleep,
    CollectedShapes& collected,
    const MeshShapeSource& meshes,
    Body& body
)
{
    const JPH::EMotionType motion = body.motion;
    const BodyShape shape = joltBodyShape(collected.shapes, meshes);
    const PhysicsObjectLayer layer = physicsObjectLayer(node.layer(), motion != JPH::EMotionType::Static);
    JPH::BodyCreationSettings
        settings(shape.shape, toJolt(body.remembered.position), toJolt(body.remembered.rotation), motion, layer);
    settings.mUserData = owner;
    if (rigidBody && motion != JPH::EMotionType::Static) {
        settings.mLinearDamping = rigidBody->linearDamping();
        settings.mAngularDamping = rigidBody->angularDamping();
        settings.mGravityFactor = rigidBody->gravityScale();
        settings.mAllowedDOFs = allowed;
        if (rigidBody->continuousCollision()) {
            settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
        }
        const float mass = rigidBody->mass();
        if (collected.shapes.empty()) {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
            settings.mMassPropertiesOverride.mMass = mass;
            settings.mMassPropertiesOverride.mInertia = JPH::Mat44::sScale(
                kSolidSphereInertia * mass * kBareBodyRadius * kBareBodyRadius
            );
        } else {
            settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
            settings.mMassPropertiesOverride.mMass = mass;
        }
    }
    const JPH::EActivation activation = motion == JPH::EMotionType::Static || asleep ? JPH::EActivation::DontActivate
                                                                                     : JPH::EActivation::Activate;
    body.id = m_interface.CreateAndAddBody(settings, activation);
    if (body.id.IsInvalid()) {
        log::error("Physics: no room for the body of node '{}', the world is full", node.name());

        return false;
    }
    if (motion == JPH::EMotionType::Static) {
        ++m_staticRevision;
    }
    body.parts = std::move(collected.parts);
    body.solePart = shape.solePart;
    m_byJoltId[body.id.GetIndexAndSequenceNumber()] = {owner, JoltBodyKind::Body};
    for (const BodyPart& part : body.parts) {
        m_colliderBodies[part.collider] = body.id;
    }

    return true;
}

void PhysicsBodies::addSensor(
    const Node& node,
    NodeId owner,
    const Pose& pose,
    PendingSensor& trigger,
    const MeshShapeSource& meshes,
    Body& body
)
{
    const BodyShape shape = joltBodyShape(std::span(&trigger.placed, 1), meshes);
    const Pose world = sensorPose(pose, trigger.offset);
    // Кинематический и никогда не спящий датчик видит и спящие тела: иначе
    // уснувшее в зоне тело выходило бы из неё.
    JPH::BodyCreationSettings settings(
        shape.shape,
        toJolt(world.position),
        toJolt(world.rotation),
        JPH::EMotionType::Kinematic,
        physicsObjectLayer(node.layer(), true)
    );
    settings.mIsSensor = true;
    settings.mAllowSleeping = false;
    settings.mCollideKinematicVsNonDynamic = trigger.detectStatic;
    settings.mUserData = owner;
    const JPH::BodyID id = m_interface.CreateAndAddBody(settings, JPH::EActivation::Activate);
    if (id.IsInvalid()) {
        log::error("Physics: no room for a trigger of node '{}', the world is full", node.name());

        return;
    }
    m_byJoltId[id.GetIndexAndSequenceNumber()] = {owner, JoltBodyKind::Sensor};
    m_colliderBodies[trigger.part.collider] = id;
    body.sensors.push_back({.id = id, .part = trigger.part, .offset = trigger.offset});
}

void PhysicsBodies::sortByDepth()
{
    m_order.clear();
    for (const auto& [owner, body] : m_bodies) {
        m_order.push_back(owner);
    }
    std::ranges::sort(m_order, [&](NodeId a, NodeId b) {
        return m_bodies.at(a).depth < m_bodies.at(b).depth;
    });
}

void PhysicsBodies::beforeStep(float stepSeconds)
{
    for (const NodeId owner : m_order) {
        Body& body = m_bodies.at(owner);
        const auto* node = dynamic_cast<const Node3D*>(m_scene.find(owner));
        if (!node) {
            continue;
        }
        const Pose pose = poseOf(node->worldMatrix());
        const bool moved = pose != body.remembered;
        body.remembered = pose;
        // Датчики тела не толкают, им скорость не нужна.
        placeSensors(body, pose);
        if (body.id.IsInvalid()) {
            continue;
        }
        if (body.motion == JPH::EMotionType::Kinematic) {
            // Без новой цели кинематическое тело шло бы дальше с прежней скоростью.
            if (moved || m_interface.IsActive(body.id)) {
                m_interface.MoveKinematic(body.id, toJolt(pose.position), toJolt(pose.rotation), stepSeconds);
            }
            continue;
        }
        if (moved) {
            m_interface.SetPositionAndRotation(
                body.id,
                toJolt(pose.position),
                toJolt(pose.rotation),
                JPH::EActivation::Activate
            );
            body.settle(pose);
            if (body.motion == JPH::EMotionType::Static) {
                markMovedStatic(body);
            }
        }
    }
}

void PhysicsBodies::place(NodeId owner)
{
    const auto found = m_bodies.find(owner);
    const auto* node = dynamic_cast<const Node3D*>(m_scene.find(owner));
    if (found == m_bodies.end() || !node) {
        return;
    }
    Body& body = found->second;
    const Pose pose = poseOf(node->worldMatrix());
    body.remembered = pose;
    body.settle(pose);
    if (!body.id.IsInvalid()) {
        const bool still = body.motion == JPH::EMotionType::Static;
        const JPH::EActivation activation = still ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
        m_interface.SetPositionAndRotation(body.id, toJolt(pose.position), toJolt(pose.rotation), activation);
        if (still) {
            markMovedStatic(body);
        }
    }
    placeSensors(body, pose);
}

void PhysicsBodies::markMovedStatic(Body& body)
{
    // Неподвижный мир звука меняется один раз: тело уходит из него в
    // подвижные меши, а дальше двигается только его меш.
    if (!body.movedStatic) {
        body.movedStatic = true;
        ++m_staticRevision;
    }
}

void PhysicsBodies::placeSensors(const Body& body, const Pose& pose)
{
    for (const Sensor& sensor : body.sensors) {
        const Pose world = sensorPose(pose, sensor.offset);
        m_interface.SetPositionAndRotation(
            sensor.id,
            toJolt(world.position),
            toJolt(world.rotation),
            JPH::EActivation::Activate
        );
    }
}

void PhysicsBodies::placeMoved()
{
    for (const NodeId owner : m_order) {
        const auto* node = dynamic_cast<const Node3D*>(m_scene.find(owner));
        if (node && poseOf(node->worldMatrix()) != m_bodies.at(owner).remembered) {
            place(owner);
        }
    }
}

void PhysicsBodies::writePose(Node& node, Body& body, const Pose& pose)
{
    auto& node3D = static_cast<Node3D&>(node);
    node3D.setWorldMatrix(worldWithPose(node3D.worldMatrix(), pose));
    body.remembered = poseOf(node3D.worldMatrix());
}

void PhysicsBodies::afterStep()
{
    // Родители раньше детей: мировое положение ребёнка пишется от нового родителя.
    for (const NodeId owner : m_order) {
        Body& body = m_bodies.at(owner);
        if (body.motion != JPH::EMotionType::Dynamic) {
            continue;
        }
        body.previous = body.current;
        if (m_interface.IsActive(body.id)) {
            JPH::RVec3 position;
            JPH::Quat rotation;
            m_interface.GetPositionAndRotation(body.id, position, rotation);
            body.current = {fromJolt(position), glm::normalize(fromJolt(rotation))};
        }
        Node* node = m_scene.find(owner);
        if (node && !body.interpolation && body.current != body.lastTarget) {
            writePose(*node, body, body.current);
            body.lastTarget = body.current;
        }
    }
}

void PhysicsBodies::interpolate(float fraction)
{
    for (const NodeId owner : m_order) {
        Body& body = m_bodies.at(owner);
        if (body.motion != JPH::EMotionType::Dynamic || !body.interpolation) {
            continue;
        }
        const Pose target = blendPoses(body.previous, body.current, fraction);
        Node* node = m_scene.find(owner);
        if (node && target != body.lastTarget) {
            writePose(*node, body, target);
            body.lastTarget = target;
        }
    }
}

void PhysicsBodies::wake(ComponentId collider)
{
    const auto found = m_colliderBodies.find(collider);
    if (found != m_colliderBodies.end() && m_interface.GetMotionType(found->second) != JPH::EMotionType::Static) {
        m_interface.ActivateBody(found->second);
    }
}

void PhysicsBodies::wakeAll()
{
    for (const auto& [owner, body] : m_bodies) {
        if (!body.id.IsInvalid() && body.motion != JPH::EMotionType::Static) {
            m_interface.ActivateBody(body.id);
        }
    }
}

void PhysicsBodies::addFoliageBody(JPH::BodyID id, NodeId owner, std::vector<std::uint32_t> instances)
{
    m_byJoltId[id.GetIndexAndSequenceNumber()] = {.owner = owner, .kind = JoltBodyKind::Foliage};
    m_foliageInstances[id.GetIndexAndSequenceNumber()] = std::move(instances);
    ++m_staticRevision;
}

void PhysicsBodies::setFoliageInstances(JPH::BodyID id, std::vector<std::uint32_t> instances)
{
    m_foliageInstances[id.GetIndexAndSequenceNumber()] = std::move(instances);
}

void PhysicsBodies::removeFoliageBody(JPH::BodyID id)
{
    notifyBodyRemoved(id);
    m_byJoltId.erase(id.GetIndexAndSequenceNumber());
    m_foliageInstances.erase(id.GetIndexAndSequenceNumber());
    ++m_staticRevision;
}

std::optional<ContactSide> PhysicsBodies::sideOf(std::uint32_t joltId, std::uint32_t part) const
{
    const auto found = m_byJoltId.find(joltId);
    if (found == m_byJoltId.end()) {
        return std::nullopt;
    }
    const auto [owner, kind, link, chain] = found->second;
    if (kind == JoltBodyKind::Character || kind == JoltBodyKind::SoftBody) {
        return ContactSide{owner, BodyPart{.collider = 0, .node = owner}, false};
    }
    if (kind == JoltBodyKind::ChainLink) {
        return ContactSide{owner, BodyPart{.collider = 0, .node = owner}, false, link};
    }
    if (kind == JoltBodyKind::Foliage) {
        const auto instances = m_foliageInstances.find(joltId);
        const std::uint32_t index = part == kSolePart ? 0 : part;
        if (instances == m_foliageInstances.end() || index >= instances->second.size()) {
            return std::nullopt;
        }

        return ContactSide{
            .owner = owner,
            .part = BodyPart{.collider = 0, .node = owner},
            .instance = static_cast<int>(instances->second[index]),
        };
    }
    const Body& body = m_bodies.at(owner);
    if (kind == JoltBodyKind::Sensor) {
        const auto it = std::ranges::find_if(body.sensors, [&](const Sensor& each) {
            return each.id.GetIndexAndSequenceNumber() == joltId;
        });

        return ContactSide{owner, it->part, true};
    }
    const std::uint32_t index = part == kSolePart ? body.solePart : part;
    if (index >= body.parts.size()) {
        return std::nullopt;
    }

    return ContactSide{owner, body.parts[index], false};
}

NodeId PhysicsBodies::ownerOf(std::uint32_t joltId) const
{
    const auto found = m_byJoltId.find(joltId);

    return found != m_byJoltId.end() ? found->second.owner : 0;
}

bool PhysicsBodies::ownedWithin(std::uint32_t joltId, NodeId root) const
{
    const NodeId owner = ownerOf(joltId);
    if (owner == 0 || root == 0) {
        return false;
    }
    for (const Node* node = m_scene.find(owner); node; node = node->parent()) {
        if (node->id() == root) {
            return true;
        }
    }

    return false;
}

bool PhysicsBodies::resting(const ContactSide& side) const
{
    if (side.link != kNoLink) {
        const auto found = m_chainLinks.find({side.owner, side.link});

        return found != m_chainLinks.end() && !m_interface.IsActive(found->second);
    }
    const auto found = m_colliderBodies.find(side.part.collider);

    return found != m_colliderBodies.end() && !m_interface.IsActive(found->second);
}

namespace {

// Поле высот сеткой с шагом не мельче cell метров: углы клеток - его
// отсчёты через stride, клетка с отсчётом без столкновений (дыра)
// пропускается. Материал - у угла клетки.
void visitCoarseHeightField(
    const JPH::TransformedShape& shape,
    const JPH::HeightFieldShape& field,
    float cell,
    NodeId owner,
    const PhysicsMaterialData& fallback,
    const std::function<void(const StaticTriangle&)>& visit
)
{
    const auto samples = static_cast<int>(field.GetSampleCount());
    if (samples < 2) {
        return;
    }
    const JPH::RMat44 world = shape.GetCenterOfMassTransform().PreScaled(shape.GetShapeScale());
    // Шаг по горизонтали: у соседних отсчётов есть и перепад высоты.
    const float spacing = std::abs(field.GetPosition(1, 0).GetX() - field.GetPosition(0, 0).GetX())
                          * std::abs(shape.GetShapeScale().GetX());
    const int stride = std::max(1, static_cast<int>(cell / std::max(spacing, 1e-6f)));
    const auto corner = [&](int x, int z) {
        const JPH::RVec3 point = world * field.GetPosition(static_cast<JPH::uint>(x), static_cast<JPH::uint>(z));
        return Vec3(
            static_cast<float>(point.GetX()),
            static_cast<float>(point.GetY()),
            static_cast<float>(point.GetZ())
        );
    };
    const auto solid = [&](int x, int z) {
        return !field.IsNoCollision(static_cast<JPH::uint>(x), static_cast<JPH::uint>(z));
    };
    const int last = samples - 1;
    for (int z = 0; z < last; z += stride) {
        const int z1 = std::min(z + stride, last);
        for (int x = 0; x < last; x += stride) {
            const int x1 = std::min(x + stride, last);
            if (!solid(x, z) || !solid(x1, z) || !solid(x, z1) || !solid(x1, z1)) {
                continue;
            }
            const auto* material = static_cast<const JoltPhysicsMaterial*>(
                field.GetMaterial(static_cast<JPH::uint>(x), static_cast<JPH::uint>(z))
            );
            StaticTriangle triangle;
            triangle.material = material ? &material->data() : &fallback;
            triangle.node = NodeRef{owner};
            // Против часовой сверху: нормали вверх.
            const Vec3 a = corner(x, z);
            const Vec3 b = corner(x1, z);
            const Vec3 c = corner(x, z1);
            const Vec3 d = corner(x1, z1);
            triangle.vertices[0] = a;
            triangle.vertices[1] = c;
            triangle.vertices[2] = d;
            visit(triangle);
            triangle.vertices[1] = d;
            triangle.vertices[2] = b;
            visit(triangle);
        }
    }
}

// Треугольники тела id в мире (или в осях toLocal) с материалом их
// коллайдера; поля высот - сеткой heightFieldCell, если он больше 0.
void visitBodyTriangles(
    const JPH::BodyInterface& bodies,
    JPH::BodyID id,
    NodeId owner,
    float heightFieldCell,
    const Mat4* toLocal,
    const std::function<void(const StaticTriangle&)>& visit
)
{
    // Jolt отдаёт треугольники пачками не меньше этого числа.
    constexpr int kBatch = JPH::Shape::cGetTrianglesMinTrianglesRequested;
    std::array<JPH::Float3, kBatch * 3> vertices{};
    std::array<const JPH::PhysicsMaterial*, kBatch> materials{};
    static const PhysicsMaterialData fallback;
    const auto emit = [&](StaticTriangle triangle) {
        if (toLocal) {
            for (Vec3& corner : triangle.vertices) {
                corner = Vec3(*toLocal * Vec4(corner, 1.0f));
            }
        }
        visit(triangle);
    };
    // Треугольники отдают только листовые фигуры: составную и сдвинутую
    // фигуру тела сначала раскладывают на них.
    JPH::AllHitCollisionCollector<JPH::TransformedShapeCollector> leaves;
    bodies.GetTransformedShape(id).CollectTransformedShapes(JPH::AABox::sBiggest(), leaves);
    for (const JPH::TransformedShape& shape : leaves.mHits) {
        if (heightFieldCell > 0.0f && shape.mShape->GetSubType() == JPH::EShapeSubType::HeightField) {
            visitCoarseHeightField(
                shape,
                static_cast<const JPH::HeightFieldShape&>(*shape.mShape),
                heightFieldCell,
                owner,
                fallback,
                emit
            );
            continue;
        }
        JPH::Shape::GetTrianglesContext context;
        shape.GetTrianglesStart(context, JPH::AABox::sBiggest(), JPH::RVec3::sZero());
        for (;;) {
            const int count = shape.GetTrianglesNext(context, kBatch, vertices.data(), materials.data());
            if (count == 0) {
                break;
            }
            for (int i = 0; i < count; ++i) {
                StaticTriangle triangle;
                for (int corner = 0; corner < 3; ++corner) {
                    const JPH::Float3& v = vertices[static_cast<std::size_t>(i * 3 + corner)];
                    triangle.vertices[corner] = {v.x, v.y, v.z};
                }
                const auto* material = static_cast<const JoltPhysicsMaterial*>(materials[static_cast<std::size_t>(i)]);
                triangle.material = material ? &material->data() : &fallback;
                triangle.node = NodeRef{owner};
                emit(triangle);
            }
        }
    }
}

} // namespace

void PhysicsBodies::forEachStaticTriangle(
    LayerMask mask,
    const std::function<void(const StaticTriangle&)>& visit,
    float heightFieldCell,
    bool withMoved
) const
{
    for (const auto& [owner, body] : m_bodies) {
        const Node* node = m_scene.find(owner);
        if (body.id.IsInvalid() || body.motion != JPH::EMotionType::Static || !node || !inMask(mask, node->layer())
            || (!withMoved && body.movedStatic)) {
            continue;
        }
        visitBodyTriangles(m_interface, body.id, owner, heightFieldCell, nullptr, visit);
    }
}

void PhysicsBodies::forEachMovedStatic(LayerMask mask, const std::function<void(NodeRef, const Pose&)>& visit) const
{
    for (const auto& [owner, body] : m_bodies) {
        const Node* node = m_scene.find(owner);
        if (!body.id.IsInvalid() && body.motion == JPH::EMotionType::Static && body.movedStatic && node
            && inMask(mask, node->layer())) {
            visit(NodeRef{owner}, body.remembered);
        }
    }
}

void PhysicsBodies::forEachBodyTriangle(NodeId owner, const std::function<void(const StaticTriangle&)>& visit) const
{
    const auto found = m_bodies.find(owner);
    if (found == m_bodies.end() || found->second.id.IsInvalid()) {
        return;
    }
    const Pose& pose = found->second.remembered;
    const Mat4 toLocal = glm::inverse(glm::translate(Mat4(1.0f), pose.position) * glm::mat4_cast(pose.rotation));
    visitBodyTriangles(m_interface, found->second.id, owner, 0.0f, &toLocal, visit);
}

JPH::BodyID PhysicsBodies::bodyOf(NodeId owner) const
{
    const auto it = m_bodies.find(owner);

    return it != m_bodies.end() ? it->second.id : JPH::BodyID();
}

void PhysicsBodies::addCharacterBody(JPH::BodyID id, NodeId owner)
{
    m_byJoltId[id.GetIndexAndSequenceNumber()] = {owner, JoltBodyKind::Character};
}

void PhysicsBodies::removeCharacterBody(JPH::BodyID id)
{
    m_byJoltId.erase(id.GetIndexAndSequenceNumber());
}

bool PhysicsBodies::isCharacterBody(std::uint32_t joltId) const
{
    const auto found = m_byJoltId.find(joltId);

    return found != m_byJoltId.end() && found->second.kind == JoltBodyKind::Character;
}

void PhysicsBodies::addSoftBody(JPH::BodyID id, NodeId owner)
{
    m_byJoltId[id.GetIndexAndSequenceNumber()] = {owner, JoltBodyKind::SoftBody};
}

void PhysicsBodies::removeSoftBody(JPH::BodyID id)
{
    m_byJoltId.erase(id.GetIndexAndSequenceNumber());
}

void PhysicsBodies::addChainLink(JPH::BodyID id, NodeId owner, ComponentId chain, int link)
{
    m_byJoltId[id.GetIndexAndSequenceNumber()] = {owner, JoltBodyKind::ChainLink, link, chain};
    m_chainLinks[{owner, link}] = id;
}

void PhysicsBodies::removeChainLink(JPH::BodyID id)
{
    const auto found = m_byJoltId.find(id.GetIndexAndSequenceNumber());
    if (found == m_byJoltId.end()) {
        return;
    }
    m_chainLinks.erase({found->second.owner, found->second.link});
    m_byJoltId.erase(found);
}

std::optional<std::pair<ComponentId, int>> PhysicsBodies::chainLinkOf(std::uint32_t joltId) const
{
    const auto found = m_byJoltId.find(joltId);
    if (found == m_byJoltId.end() || found->second.kind != JoltBodyKind::ChainLink) {
        return std::nullopt;
    }

    return std::pair{found->second.chain, found->second.link};
}

} // namespace yqlora
