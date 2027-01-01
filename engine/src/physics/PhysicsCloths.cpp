// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsCloths.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/physics/Cloth.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/PhysicsLayers.hpp"
#include "yqlora/physics/PhysicsMaterialCache.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/RuntimeMeshes.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>
#include <Jolt/Physics/SoftBody/SoftBodyMotionProperties.h>
#include <Jolt/Physics/SoftBody/SoftBodySharedSettings.h>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace yqlora {

namespace {

// Так называется хозяин меша из кода в инспекторе MeshRenderer.
constexpr char kMeshOwner[] = "Cloth";

// Податливость Jolt (м/Н, обратная жёсткости) по жёсткости от 0 до 1 -
// по степени между мягчайшей и жёстчайшей: на глаз ткань меняется с
// порядком податливости, а не с ней самой.
constexpr float kSoftestCompliance = 1.0e-2f;
constexpr float kStiffestCompliance = 1.0e-7f;

// Дальние связи с ближайшей закреплённой вершиной (LRA Jolt) не дают
// висящей ткани вытянуться за малое число итераций: вершина не дальше
// своего расстояния по ткани, умноженного на 1 + kLraSlack, а у совсем
// мягкой на растяжение ткани - ещё на kSoftestLraStretch больше.
constexpr float kLraSlack = 0.01f;
constexpr float kSoftestLraStretch = 1.0f;

float complianceOf(float stiffness)
{
    if (stiffness >= 1.0f) {
        return 0.0f;
    }

    return kSoftestCompliance * std::pow(kStiffestCompliance / kSoftestCompliance, stiffness);
}

// Сдвиг и изгиб с жёсткостью 0 - без ограничений (так их выключает Jolt).
float optionalComplianceOf(float stiffness)
{
    return stiffness > 0.0f ? complianceOf(stiffness) : FLT_MAX;
}

Node3D* nodeOf(const Cloth& cloth)
{
    return dynamic_cast<Node3D*>(cloth.owner());
}

MeshRenderer* rendererOf(const Cloth& cloth)
{
    Node* node = cloth.owner();
    auto* renderer = node ? node->getComponent<MeshRenderer>() : nullptr;

    return renderer && renderer->activeAndEnabled() ? renderer : nullptr;
}

Vec3 transformPoint(const Mat4& matrix, const Vec3& point)
{
    return Vec3(matrix * Vec4(point, 1.0f));
}

JPH::SoftBodyMotionProperties& softOf(JPH::Body& body)
{
    return *static_cast<JPH::SoftBodyMotionProperties*>(body.GetMotionProperties());
}

const JPH::SoftBodyMotionProperties& softOf(const JPH::Body& body)
{
    return *static_cast<const JPH::SoftBodyMotionProperties*>(body.GetMotionProperties());
}

} // namespace

PhysicsCloths::PhysicsCloths(
    Scene& scene,
    JPH::PhysicsSystem& system,
    PhysicsBodies& bodies,
    PhysicsMaterialCache& materials,
    JPH::TempAllocator& allocator
)
    : m_scene(scene)
    , m_system(system)
    , m_bodies(bodies)
    , m_materials(materials)
    , m_allocator(allocator)
{
}

PhysicsCloths::~PhysicsCloths()
{
    // Мир уходит вместе со сценой: компоненты тканей могли уйти раньше,
    // поэтому рендереров не касаемся, только своих мешей из кода.
    for (auto& [id, entry] : m_cloths) {
        destroy(entry);
        if (entry.runtimeMesh.id != 0) {
            removeRuntimeMesh(m_scene.services(), entry.runtimeMesh);
        }
    }
}

void PhysicsCloths::changed(Cloth& cloth)
{
    Entry& entry = m_cloths[cloth.id()];
    entry.cloth = &cloth;
    entry.dirty = true;
}

void PhysicsCloths::tuned(Cloth& cloth)
{
    const auto found = m_cloths.find(cloth.id());
    if (found != m_cloths.end()) {
        found->second.tune = true;
    }
}

void PhysicsCloths::left(const Cloth& cloth)
{
    const auto found = m_cloths.find(cloth.id());
    if (found == m_cloths.end()) {
        return;
    }
    destroy(found->second);
    releaseMesh(found->second);
    m_cloths.erase(found);
}

std::vector<Mat4> PhysicsCloths::jointWorlds(const Entry& entry) const
{
    std::vector<Mat4> worlds = entry.jointWorlds;
    worlds.resize(entry.joints.size(), Mat4(1.0f));
    for (std::size_t i = 0; i < entry.joints.size(); ++i) {
        if (const auto* node = dynamic_cast<const Node3D*>(m_scene.find(entry.joints[i]))) {
            worlds[i] = node->worldMatrix();
        }
    }

    return worlds;
}

void PhysicsCloths::build(Entry& entry)
{
    entry.dirty = false;
    entry.tune = false;
    const Cloth& cloth = *entry.cloth;
    const Node3D& node = *nodeOf(cloth);
    const MeshRenderer* renderer = rendererOf(cloth);
    const LoadedData<MeshData> source = renderer ? m_scene.services().resources().get<MeshData>(renderer->mesh().id)
                                                 : LoadedData<MeshData>{};
    if (!source || source.data->vertices.empty()) {
        releaseMesh(entry);

        return;
    }
    // Прежние частицы остаются, если меш тот же: перестройка по новым
    // значениям не сбрасывает ткань в позу меша.
    const bool sameMesh = entry.source == renderer->mesh().id && entry.sourceRevision == source.revision
                          && !entry.current.empty();
    const std::vector<Vec3> kept = sameMesh ? entry.current : std::vector<Vec3>{};
    entry.source = renderer->mesh().id;
    entry.sourceRevision = source.revision;
    entry.mesh = weldClothMesh(*source.data);
    entry.layer = node.layer();
    entry.drawn = *source.data;
    entry.stale = true;

    const Mat4 nodeWorld = node.worldMatrix();
    const std::size_t count = entry.mesh.positions.size();
    std::vector<Vec3> world(count);
    for (std::size_t i = 0; i < count; ++i) {
        world[i] = i < kept.size() ? kept[i] : transformPoint(nodeWorld, entry.mesh.positions[i]);
    }
    const std::vector<float> masses = clothParticleMasses(entry.mesh, world, cloth.massPerArea());
    const Vec3 origin = Vec3(nodeWorld[3]);

    JPH::Ref<JPH::SoftBodySharedSettings> settings = new JPH::SoftBodySharedSettings;
    settings->mVertices.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const bool pinned = cloth.pinWeight(static_cast<int>(i)) <= kPinnedWeight;
        const Vec3 local = world[i] - origin;
        settings->mVertices.emplace_back(JPH::Float3(local.x, local.y, local.z), JPH::Float3(0.0f, 0.0f, 0.0f));
        settings->mVertices.back().mInvMass = pinned ? 0.0f : 1.0f / masses[i];
    }
    for (const auto& triangle : entry.mesh.triangles) {
        settings->AddFace(JPH::SoftBodySharedSettings::Face(triangle[0], triangle[1], triangle[2]));
    }
    const JPH::SoftBodySharedSettings::VertexAttributes attributes(
        complianceOf(cloth.stretchStiffness()),
        optionalComplianceOf(cloth.shearStiffness()),
        optionalComplianceOf(cloth.bendStiffness()),
        JPH::SoftBodySharedSettings::ELRAType::GeodesicDistance,
        1.0f + kLraSlack + (1.0f - cloth.stretchStiffness()) * kSoftestLraStretch
    );
    // Изгиб - расстоянием через вершину, а не углом между треугольниками:
    // угловой изгиб Jolt раскачивает ткань, перегнутую через острое ребро
    // (скатерть на ящике), и она не успокаивается.
    settings->CreateConstraints(&attributes, 1, JPH::SoftBodySharedSettings::EBendType::Distance);

    // Суставы: узел ткани и узлы якорей. Вершина в позе привязки - в осях
    // тела при создании (от origin), поэтому обратная матрица привязки
    // сначала возвращает её в мир.
    entry.joints = {node.id()};
    std::vector<int> jointOf(count, 0);
    for (const ClothAnchor& anchor : cloth.anchors()) {
        if (!dynamic_cast<const Node3D*>(m_scene.find(anchor.node.id)) || anchor.node.id == node.id()) {
            continue;
        }
        const auto joint = static_cast<int>(entry.joints.size());
        entry.joints.push_back(anchor.node.id);
        for (const int vertex : anchor.vertices) {
            if (vertex >= 0 && static_cast<std::size_t>(vertex) < count) {
                jointOf[static_cast<std::size_t>(vertex)] = joint;
            }
        }
    }
    entry.jointWorlds.clear();
    entry.jointWorlds = jointWorlds(entry);
    const Mat4 fromBody = glm::translate(Mat4(1.0f), origin);
    for (std::size_t joint = 0; joint < entry.joints.size(); ++joint) {
        settings->mInvBindMatrices.emplace_back(
            static_cast<JPH::uint32>(joint),
            toJolt(glm::inverse(entry.jointWorlds[joint]) * fromBody)
        );
    }
    for (std::size_t i = 0; i < count; ++i) {
        const float weight = cloth.pinWeight(static_cast<int>(i));
        if (weight >= kFreeWeight) {
            continue;
        }
        // Задний упор (back stop) Jolt не нужен: расстояние упора не меньше
        // наибольшего - упор выключен.
        JPH::SoftBodySharedSettings::Skinned
            skinned(static_cast<JPH::uint32>(i), weight * cloth.pinDistance(), FLT_MAX, 0.0f);
        skinned.mWeights[0] = JPH::SoftBodySharedSettings::SkinWeight(static_cast<JPH::uint32>(jointOf[i]), 1.0f);
        settings->mSkinnedConstraints.push_back(skinned);
    }
    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    settings->mMaterials = {
        m_materials.material(m_scene.services().resources(), physics.materialFor(cloth.material()))
    };
    settings->CalculateSkinnedConstraintNormals();
    settings->Optimize();

    JPH::SoftBodyCreationSettings
        creation(settings, JPH::RVec3(toJolt(origin)), JPH::Quat::sIdentity(), physicsObjectLayer(node.layer(), true));
    creation.mUserData = node.id();
    creation.mNumIterations = static_cast<JPH::uint32>(cloth.iterations());
    creation.mLinearDamping = cloth.damping();
    creation.mVertexRadius = cloth.thickness();
    // Ткань видна с обеих сторон: луч попадает в неё с любой.
    creation.mFacesDoubleSided = true;
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    entry.id = bodies.CreateAndAddSoftBody(creation, JPH::EActivation::Activate);
    if (entry.id.IsInvalid()) {
        log::error("Physics: no room for the soft body of cloth '{}', the world is full", node.name());

        return;
    }
    m_bodies.addSoftBody(entry.id, node.id());
    entry.stepNode = nodeWorld;
    skin(entry, true);
    entry.current = particles(entry);
    entry.previous = entry.current;

    const EngineServices& services = m_scene.services();
    if (entry.runtimeMesh.id == 0 || !updateRuntimeMesh(services, entry.runtimeMesh, entry.drawn)) {
        entry.runtimeMesh = addRuntimeMesh(services, entry.drawn);
    }
    if (auto* drawing = rendererOf(cloth)) {
        drawing->setRuntimeMesh(entry.runtimeMesh, kMeshOwner);
    }
}

void PhysicsCloths::destroy(Entry& entry)
{
    if (entry.id.IsInvalid()) {
        return;
    }
    m_filters.erase(entry.id.GetIndexAndSequenceNumber());
    m_bodies.removeSoftBody(entry.id);
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    bodies.RemoveBody(entry.id);
    bodies.DestroyBody(entry.id);
    entry.id = JPH::BodyID();
}

void PhysicsCloths::releaseMesh(Entry& entry)
{
    if (entry.runtimeMesh.id == 0) {
        return;
    }
    if (entry.cloth) {
        if (Node* node = entry.cloth->owner()) {
            auto* renderer = node->getComponent<MeshRenderer>();
            if (renderer && renderer->runtimeMesh() == entry.runtimeMesh) {
                renderer->setRuntimeMesh({}, {});
            }
        }
    }
    removeRuntimeMesh(m_scene.services(), entry.runtimeMesh);
    entry.runtimeMesh = {};
    entry.current.clear();
    entry.previous.clear();
}

void PhysicsCloths::configure(Entry& entry)
{
    entry.tune = false;
    const Cloth& cloth = *entry.cloth;
    const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
    if (!lock.Succeeded()) {
        return;
    }
    JPH::Body& body = lock.GetBody();
    JPH::SoftBodyMotionProperties& soft = softOf(body);
    soft.SetNumIterations(static_cast<JPH::uint32>(cloth.iterations()));
    soft.SetLinearDamping(cloth.damping());
    soft.SetVertexRadius(cloth.thickness());
}

void PhysicsCloths::skin(Entry& entry, bool twice)
{
    const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
    if (!lock.Succeeded()) {
        return;
    }
    JPH::Body& body = lock.GetBody();
    JPH::SoftBodyMotionProperties& soft = softOf(body);
    if (soft.GetSettings()->mSkinnedConstraints.empty()) {
        return;
    }
    const JPH::RMat44 centerOfMass = body.GetCenterOfMassTransform();
    const JPH::Mat44 toBody = centerOfMass.InversedRotationTranslation();
    std::vector<JPH::Mat44> matrices;
    matrices.reserve(entry.jointWorlds.size());
    for (const Mat4& world : entry.jointWorlds) {
        matrices.push_back(toBody * toJolt(world));
    }
    const auto count = static_cast<JPH::uint>(matrices.size());
    soft.SkinVertices(centerOfMass, matrices.data(), count, false, m_allocator);
    if (twice) {
        soft.SkinVertices(centerOfMass, matrices.data(), count, false, m_allocator);
    }
}

std::vector<Vec3> PhysicsCloths::particles(const Entry& entry) const
{
    std::vector<Vec3> world;
    const JPH::BodyLockRead lock(m_system.GetBodyLockInterface(), entry.id);
    if (!lock.Succeeded()) {
        return world;
    }
    const JPH::Body& body = lock.GetBody();
    const JPH::RMat44 centerOfMass = body.GetCenterOfMassTransform();
    const auto& vertices = softOf(body).GetVertices();
    world.reserve(vertices.size());
    for (const auto& vertex : vertices) {
        world.push_back(fromJolt(centerOfMass * vertex.mPosition));
    }

    return world;
}

void PhysicsCloths::sync()
{
    for (auto& [id, entry] : m_cloths) {
        const Cloth& cloth = *entry.cloth;
        const Node3D* node = nodeOf(cloth);
        const MeshRenderer* renderer = rendererOf(cloth);
        // Мягкое тело только в идущей сцене: в редактируемой ткань - меш как есть.
        if (!m_scene.playing() || !node || !renderer || !cloth.activeAndEnabled()) {
            destroy(entry);
            releaseMesh(entry);
            continue;
        }
        const LoadedData<MeshData> source = m_scene.services().resources().get<MeshData>(renderer->mesh().id);
        const bool meshChanged = renderer->mesh().id != entry.source
                                 || (source && source.revision != entry.sourceRevision);
        if (entry.id.IsInvalid() || entry.dirty || meshChanged || entry.layer != node->layer()) {
            destroy(entry);
            build(entry);
            continue;
        }
        if (entry.tune) {
            configure(entry);
        }
    }
}

void PhysicsCloths::beforeStep()
{
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (auto& [id, entry] : m_cloths) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        const Cloth& cloth = *entry.cloth;
        m_filters[entry.id.GetIndexAndSequenceNumber()] = {cloth.collisionLayers(), cloth.collideWithCharacters()};
        entry.stepNode = nodeOf(cloth)->worldMatrix();
        std::vector<Mat4> worlds = jointWorlds(entry);
        // Сдвинутый якорь будит уснувшую ткань: иначе её закреплённые
        // вершины остались бы на прежнем месте.
        if (worlds != entry.jointWorlds) {
            bodies.ActivateBody(entry.id);
        }
        entry.jointWorlds = std::move(worlds);
        skin(entry, false);
    }
}

void PhysicsCloths::afterStep()
{
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    for (auto& [id, entry] : m_cloths) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        entry.previous = entry.current;
        if (bodies.IsActive(entry.id)) {
            entry.current = particles(entry);
        }
    }
}

void PhysicsCloths::interpolate(float fraction)
{
    std::vector<Vec3> local;
    for (auto& [id, entry] : m_cloths) {
        const Node3D* node = entry.cloth ? nodeOf(*entry.cloth) : nullptr;
        if (entry.id.IsInvalid() || !node || entry.current.size() != entry.mesh.positions.size()) {
            continue;
        }
        const Mat4& nodeWorld = node->worldMatrix();
        const bool moving = entry.previous != entry.current;
        // Всё стоит, а узел там же, где при последней записи: писать нечего.
        if (!moving && !entry.stale && nodeWorld == entry.drawnNode) {
            continue;
        }
        const Mat4 toLocal = glm::inverse(nodeWorld);
        local.resize(entry.current.size());
        for (std::size_t i = 0; i < local.size(); ++i) {
            const Vec3 world = i < entry.previous.size() ? glm::mix(entry.previous[i], entry.current[i], fraction)
                                                         : entry.current[i];
            local[i] = transformPoint(toLocal, world);
        }
        poseClothVertices(entry.mesh, local, entry.drawn);
        updateRuntimeMesh(m_scene.services(), entry.runtimeMesh, entry.drawn);
        entry.drawnNode = nodeWorld;
        entry.stale = false;
    }
}

void PhysicsCloths::teleport(const Cloth& cloth)
{
    const auto found = m_cloths.find(cloth.id());
    const Node3D* node = nodeOf(cloth);
    if (found == m_cloths.end() || found->second.id.IsInvalid() || !node) {
        return;
    }
    Entry& entry = found->second;
    const Mat4 shift = node->worldMatrix() * glm::inverse(entry.stepNode);
    const Mat3 turn(shift);
    {
        const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
        if (!lock.Succeeded()) {
            return;
        }
        JPH::Body& body = lock.GetBody();
        const JPH::RMat44 centerOfMass = body.GetCenterOfMassTransform();
        const JPH::RMat44 toBody = centerOfMass.InversedRotationTranslation();
        for (auto& vertex : softOf(body).GetVertices()) {
            const Vec3 world = transformPoint(shift, fromJolt(centerOfMass * vertex.mPosition));
            vertex.mPosition = toBody * toJolt(world);
            vertex.mVelocity = toJolt(turn * fromJolt(vertex.mVelocity));
        }
    }
    m_system.GetBodyInterface().ActivateBody(entry.id);
    entry.stepNode = node->worldMatrix();
    entry.jointWorlds = jointWorlds(entry);
    skin(entry, true);
    entry.current = particles(entry);
    entry.previous = entry.current;
}

void PhysicsCloths::addImpulse(const Cloth& cloth, const Vec3& position, const Vec3& impulse, float radius)
{
    const Entry* entry = entryOf(cloth);
    if (!entry || radius <= 0.0f) {
        return;
    }
    {
        const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry->id);
        if (!lock.Succeeded()) {
            return;
        }
        JPH::Body& body = lock.GetBody();
        const JPH::RMat44 centerOfMass = body.GetCenterOfMassTransform();
        auto& vertices = softOf(body).GetVertices();
        const auto reached = [&](const JPH::SoftBodyVertex& vertex) {
            return vertex.mInvMass > 0.0f
                   && glm::length(fromJolt(centerOfMass * vertex.mPosition) - position) <= radius;
        };
        float mass = 0.0f;
        for (const auto& vertex : vertices) {
            mass += reached(vertex) ? 1.0f / vertex.mInvMass : 0.0f;
        }
        if (mass <= 0.0f) {
            return;
        }
        const JPH::Vec3 change = toJolt(impulse / mass);
        for (auto& vertex : vertices) {
            if (reached(vertex)) {
                vertex.mVelocity += change;
            }
        }
    }
    m_system.GetBodyInterface().ActivateBody(entry->id);
}

const PhysicsCloths::Entry* PhysicsCloths::entryOf(const Cloth& cloth) const
{
    const auto found = m_cloths.find(cloth.id());

    return found != m_cloths.end() && !found->second.id.IsInvalid() ? &found->second : nullptr;
}

int PhysicsCloths::vertexCount(const Cloth& cloth) const
{
    const Entry* entry = entryOf(cloth);

    return entry ? static_cast<int>(entry->current.size()) : 0;
}

Vec3 PhysicsCloths::vertexPosition(const Cloth& cloth, int vertex) const
{
    const Entry* entry = entryOf(cloth);
    if (!entry || vertex < 0 || static_cast<std::size_t>(vertex) >= entry->current.size()) {
        return Vec3(0.0f);
    }

    return entry->current[static_cast<std::size_t>(vertex)];
}

std::size_t PhysicsCloths::softBodyCount() const
{
    return static_cast<std::size_t>(std::ranges::count_if(m_cloths, [](const auto& item) {
        return !item.second.id.IsInvalid();
    }));
}

JPH::SoftBodyValidateResult PhysicsCloths::OnSoftBodyContactValidate(
    const JPH::Body& softBody,
    const JPH::Body& otherBody,
    JPH::SoftBodyContactSettings& /*settings*/
)
{
    const auto found = m_filters.find(softBody.GetID().GetIndexAndSequenceNumber());
    if (found == m_filters.end()) {
        return JPH::SoftBodyValidateResult::AcceptContact;
    }
    const Filter& filter = found->second;
    const int layer = nodeLayerOf(static_cast<PhysicsObjectLayer>(otherBody.GetObjectLayer()));
    const bool character = m_bodies.isCharacterBody(otherBody.GetID().GetIndexAndSequenceNumber());
    const bool accepted = inMask(filter.mask, layer) && (filter.characters || !character);

    return accepted ? JPH::SoftBodyValidateResult::AcceptContact : JPH::SoftBodyValidateResult::RejectContact;
}

} // namespace yqlora
