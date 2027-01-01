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
#include "yqlora/render/Camera3D.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/RenderSystem.hpp"
#include "yqlora/render/RuntimeMeshes.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/wind/WindSystem.hpp"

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

// Изменение скорости частицы воздухом за шаг, м/с, которое будит уснувшую
// ткань: меньше него ткань в штиль спит.
constexpr float kWakingSpeedChange = 1.0e-3f;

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
    entry.frozen = false;
    entry.iterations = cloth.iterations();
    bound(entry);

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
    plan();
}

void PhysicsCloths::beforeStep(float stepSeconds)
{
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    const float airDensity = physicsSettingsOf(m_scene.services()).airDensity();
    const WindSystem* wind = m_scene.system<WindSystem>();
    for (auto& [id, entry] : m_cloths) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        // Замершая ткань стоит, даже если её задело тело или сдвинулся якорь.
        if (entry.frozen) {
            bodies.DeactivateBody(entry.id);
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
        blow(entry, stepSeconds, airDensity, wind);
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
            bound(entry);
        }
    }
}

void PhysicsCloths::interpolate(float fraction)
{
    std::vector<Vec3> local;
    for (auto& [id, entry] : m_cloths) {
        const Node3D* node = entry.cloth ? nodeOf(*entry.cloth) : nullptr;
        // Меш замершей ткани - в осях узла: он и так едет с ним.
        if (entry.id.IsInvalid() || entry.frozen || !node || entry.current.size() != entry.mesh.positions.size()) {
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

void PhysicsCloths::carry(Entry& entry, const Mat4& shift)
{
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
    entry.stepNode = nodeOf(*entry.cloth)->worldMatrix();
    entry.jointWorlds = jointWorlds(entry);
    skin(entry, true);
    entry.current = particles(entry);
    entry.previous = entry.current;
    bound(entry);
}

void PhysicsCloths::teleport(const Cloth& cloth)
{
    const auto found = m_cloths.find(cloth.id());
    const Node3D* node = nodeOf(cloth);
    if (found == m_cloths.end() || found->second.id.IsInvalid() || !node) {
        return;
    }
    Entry& entry = found->second;
    // Замершую ткань перенесёт её оттаивание: она и так едет с узлом.
    if (entry.frozen) {
        return;
    }
    carry(entry, node->worldMatrix() * glm::inverse(entry.stepNode));
    m_system.GetBodyInterface().ActivateBody(entry.id);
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

    const Vec3& position = entry->current[static_cast<std::size_t>(vertex)];
    if (!entry->frozen) {
        return position;
    }
    // Замершая ткань едет с узлом в последней позе.
    const Mat4 shift = nodeOf(*entry->cloth)->worldMatrix() * glm::inverse(entry->frozenNode);

    return transformPoint(shift, position);
}

bool PhysicsCloths::frozen(const Cloth& cloth) const
{
    const Entry* entry = entryOf(cloth);

    return !entry || entry->frozen;
}

int PhysicsCloths::activeIterations(const Cloth& cloth) const
{
    const Entry* entry = entryOf(cloth);

    return entry && !entry->frozen ? entry->iterations : 0;
}

void PhysicsCloths::bound(Entry& entry)
{
    if (entry.current.empty()) {
        return;
    }
    Vec3 low = entry.current.front();
    Vec3 high = low;
    for (const Vec3& point : entry.current) {
        low = glm::min(low, point);
        high = glm::max(high, point);
    }
    entry.center = (low + high) * 0.5f;
    entry.radius = glm::length(high - low) * 0.5f;
}

void PhysicsCloths::freeze(Entry& entry)
{
    entry.frozen = true;
    entry.frozenNode = nodeOf(*entry.cloth)->worldMatrix();
    entry.previous = entry.current;
    m_system.GetBodyInterface().DeactivateBody(entry.id);
}

void PhysicsCloths::thaw(Entry& entry)
{
    entry.frozen = false;
    // Пока ткань стояла, узел мог уехать: частицы - туда же, что и меш.
    carry(entry, nodeOf(*entry.cloth)->worldMatrix() * glm::inverse(entry.frozenNode));
    m_system.GetBodyInterface().ActivateBody(entry.id);
}

void PhysicsCloths::plan()
{
    const auto* render = m_scene.system<RenderSystem>();
    const Camera3D* camera = render ? render->mainCamera() : nullptr;
    const Vec3 eye = camera ? camera->worldPosition() : Vec3(0.0f);
    const Vec3 forward = camera ? camera->worldForward() : Vec3(0.0f);
    std::vector<Entry*> simulated;
    std::vector<ClothDemand> demands;
    for (auto& [id, entry] : m_cloths) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        const Cloth& cloth = *entry.cloth;
        const auto particles = static_cast<int>(entry.mesh.positions.size());
        if (particles > cloth.maxVertices()) {
            if (!entry.warnedSize) {
                entry.warnedSize = true;
                log::warn(
                    "Physics: cloth '{}' has {} particles, more than its maxVertices {}; it does not simulate",
                    cloth.owner()->name(),
                    particles,
                    cloth.maxVertices()
                );
            }
            entry.level = ClothLevel::Frozen;
            continue;
        }
        // Без камеры дальности нет: все ткани рядом.
        // Замершая ткань едет с узлом: её шар - туда же.
        const Vec3 center = entry.frozen ? transformPoint(
                                               nodeOf(cloth)->worldMatrix() * glm::inverse(entry.frozenNode),
                                               entry.center
                                           )
                                         : entry.center;
        const float distance = camera ? std::max(glm::length(center - eye) - entry.radius, 0.0f) : 0.0f;
        entry.level = clothLevelAt(entry.level, distance, cloth.simulateDistance(), cloth.reducedDistance());
        if (entry.level != ClothLevel::Frozen) {
            simulated.push_back(&entry);
            demands.push_back({particles, distance});
        }
    }
    const std::vector<bool> over = clothBudgetFreezes(demands, physicsSettingsOf(m_scene.services()).clothBudget());

    std::size_t next = 0;
    for (auto& [id, entry] : m_cloths) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        const bool inBudget = next < simulated.size() && simulated[next] == &entry ? !over[next++] : false;
        const bool freezing = entry.level == ClothLevel::Frozen || !inBudget;
        if (freezing != entry.frozen) {
            freezing ? freeze(entry) : thaw(entry);
        }
        if (freezing) {
            continue;
        }
        const Cloth& cloth = *entry.cloth;
        const bool seen = !camera || insideViewCone(eye, forward, camera->fovDegrees(), entry.center, entry.radius);
        const int iterations = entry.level == ClothLevel::Full && seen ? cloth.iterations() : cloth.reducedIterations();
        if (iterations != entry.iterations) {
            entry.iterations = iterations;
            const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
            if (lock.Succeeded()) {
                softOf(lock.GetBody()).SetNumIterations(static_cast<JPH::uint32>(iterations));
            }
        }
    }
}

void PhysicsCloths::blow(Entry& entry, float stepSeconds, float airDensity, const WindSystem* wind)
{
    const Cloth& cloth = *entry.cloth;
    const float drag = 0.5f * airDensity * cloth.dragCoefficient();
    const float lift = 0.5f * airDensity * cloth.liftCoefficient();
    if (drag <= 0.0f && lift <= 0.0f) {
        return;
    }
    const float influence = cloth.windInfluence();
    bool blown = false;
    {
        const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
        if (!lock.Succeeded()) {
            return;
        }
        JPH::Body& body = lock.GetBody();
        JPH::SoftBodyMotionProperties& soft = softOf(body);
        auto& vertices = soft.GetVertices();
        const JPH::RMat44 centerOfMass = body.GetCenterOfMassTransform();
        // Ветер - в частицах: их меньше, чем граней, а грань берёт среднее.
        std::vector<Vec3> winds(vertices.size(), Vec3(0.0f));
        if (wind && influence > 0.0f) {
            for (std::size_t i = 0; i < vertices.size(); ++i) {
                winds[i] = wind->velocityAt(fromJolt(centerOfMass * vertices[i].mPosition)) * influence;
            }
        }
        std::vector<Vec3> changes(vertices.size(), Vec3(0.0f));
        for (const JPH::SoftBodySharedSettings::Face& face : soft.GetFaces()) {
            const auto& a = vertices[face.mVertex[0]];
            const auto& b = vertices[face.mVertex[1]];
            const auto& c = vertices[face.mVertex[2]];
            const Vec3 cross = fromJolt((b.mPosition - a.mPosition).Cross(c.mPosition - a.mPosition));
            const float doubleArea = glm::length(cross);
            if (doubleArea <= math::kEpsilon) {
                continue;
            }
            const float area = 0.5f * doubleArea;
            const Vec3 normal = cross / doubleArea;
            const Vec3 faceVelocity = fromJolt(a.mVelocity + b.mVelocity + c.mVelocity) / 3.0f;
            const Vec3 air = (winds[face.mVertex[0]] + winds[face.mVertex[1]] + winds[face.mVertex[2]]) / 3.0f;
            const Vec3 relative = air - faceVelocity;
            const float across = glm::dot(relative, normal);
            const float speed = glm::length(relative);
            if (speed <= math::kEpsilon) {
                continue;
            }
            // Сопротивление - поперёк грани, подъём - вбок от потока к той
            // стороне грани, на которую он дует.
            Vec3 force = normal * (drag * area * across * std::abs(across));
            const Vec3 facing = across < 0.0f ? -normal : normal;
            const Vec3 side = facing - relative * (glm::dot(facing, relative) / (speed * speed));
            const float sideLength = glm::length(side);
            if (lift > 0.0f && sideLength > math::kEpsilon) {
                const float cosine = std::abs(across) / speed;
                const float sine = std::sqrt(std::max(1.0f - cosine * cosine, 0.0f));
                force += side / sideLength * (lift * area * speed * speed * cosine * sine);
            }
            for (const JPH::uint32 corner : face.mVertex) {
                changes[corner] += force / static_cast<float>(MeshData::kTriangleCorners);
            }
        }
        for (std::size_t i = 0; i < vertices.size(); ++i) {
            auto& vertex = vertices[i];
            if (vertex.mInvMass <= 0.0f) {
                continue;
            }
            const Vec3 relative = winds[i] - fromJolt(vertex.mVelocity);
            Vec3 change = changes[i] * (vertex.mInvMass * stepSeconds);
            // Воздух не разгоняет частицу сильнее, чем до его скорости:
            // лёгкая ткань в сильном ветре иначе перелетала бы его и дрожала.
            const float limit = glm::length(relative);
            const float length = glm::length(change);
            if (length > limit) {
                change *= limit / length;
            }
            vertex.mVelocity += toJolt(change);
            blown = blown || length > kWakingSpeedChange;
        }
    }
    // Ветер будит уснувшую ткань.
    if (blown && !m_system.GetBodyInterface().IsActive(entry.id)) {
        m_system.GetBodyInterface().ActivateBody(entry.id);
    }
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
