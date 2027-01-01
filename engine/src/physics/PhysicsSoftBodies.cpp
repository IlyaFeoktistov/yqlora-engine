// Jolt.h - первым: остальные заголовки Jolt на него опираются.
#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsSoftBodies.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/debug/DebugLines.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/PhysicsLayers.hpp"
#include "yqlora/physics/PhysicsMaterialCache.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/SoftBody.hpp"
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
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <utility>

namespace yqlora {

namespace {

// Изменение скорости частицы воздухом за шаг, м/с, которое будит уснувшее
// тело: меньше него тело в штиль спит.
constexpr float kWakingSpeedChange = 1.0e-3f;

// Канал physics.cloth: крест частицы, м, и стрелка ускорения от воздуха -
// путь за kAirArrowSeconds с, короче kMinAirArrow м/с^2 - без стрелки.
const Vec4 kFreeParticleColor(0.9f, 0.9f, 0.9f, 1.0f);
const Vec4 kPinnedParticleColor(1.0f, 0.3f, 0.3f, 1.0f);
const Vec4 kAirColor(0.3f, 0.8f, 1.0f, 1.0f);
constexpr float kParticleMarkSize = 0.02f;
constexpr float kPinnedMarkSize = 0.05f;
constexpr float kAirArrowSeconds = 0.05f;
constexpr float kMinAirArrow = 0.1f;

// Больше шагов за кадр просмотр не делает: долгий кадр не догоняется.
constexpr int kMaxPreviewSteps = 4;

Node3D* nodeOf(const SoftBody& softBody)
{
    return dynamic_cast<Node3D*>(softBody.owner());
}

MeshRenderer* rendererOf(const SoftBody& softBody)
{
    Node* node = softBody.owner();
    auto* renderer = node ? node->getComponent<MeshRenderer>() : nullptr;

    return renderer && renderer->activeAndEnabled() ? renderer : nullptr;
}

// Кратчайшие расстояния по рёбрам от закреплённых частиц (Дейкстра):
// длины дальних связей тела из явных рёбер; у недостижимой - бесконечность.
// Ближайшая закреплённая - в from.
void pathsFromPins(const SoftBodyPlan& plan, std::vector<float>& distance, std::vector<std::uint32_t>& from)
{
    const std::size_t count = plan.rest.size();
    distance.assign(count, std::numeric_limits<float>::max());
    from.assign(count, 0);
    std::vector<std::vector<std::pair<std::uint32_t, float>>> links(count);
    for (const SoftEdge& edge : plan.edges) {
        links[edge.a].emplace_back(edge.b, edge.restLength);
        links[edge.b].emplace_back(edge.a, edge.restLength);
    }
    using Step = std::pair<float, std::uint32_t>;
    std::priority_queue<Step, std::vector<Step>, std::greater<>> open;
    for (const SoftPin& pin : plan.pins) {
        if (pin.maxDistance <= 0.0f) {
            distance[pin.vertex] = 0.0f;
            from[pin.vertex] = pin.vertex;
            open.emplace(0.0f, pin.vertex);
        }
    }
    while (!open.empty()) {
        const auto [reached, vertex] = open.top();
        open.pop();
        if (reached > distance[vertex]) {
            continue;
        }
        for (const auto& [next, length] : links[vertex]) {
            if (reached + length < distance[next]) {
                distance[next] = reached + length;
                from[next] = from[vertex];
                open.emplace(distance[next], next);
            }
        }
    }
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

PhysicsSoftBodies::PhysicsSoftBodies(
    Scene& scene,
    JPH::PhysicsSystem& system,
    PhysicsBodies& bodies,
    PhysicsMaterialCache& materials,
    ClothBindingCache& bindings,
    JPH::TempAllocator& allocator
)
    : m_scene(scene)
    , m_system(system)
    , m_bodies(bodies)
    , m_materials(materials)
    , m_bindings(bindings)
    , m_allocator(allocator)
{
}

PhysicsSoftBodies::~PhysicsSoftBodies()
{
    // Мир уходит вместе со сценой: компоненты тканей могли уйти раньше,
    // поэтому рендереров не касаемся, только своих мешей из кода.
    for (auto& [id, entry] : m_entries) {
        destroy(entry);
        if (entry.ownsMesh && entry.runtimeMesh.id != 0) {
            removeRuntimeMesh(m_scene.services(), entry.runtimeMesh);
        }
    }
}

void PhysicsSoftBodies::changed(SoftBody& softBody)
{
    Entry& entry = m_entries[softBody.id()];
    entry.body = &softBody;
    entry.dirty = true;
}

void PhysicsSoftBodies::tuned(SoftBody& softBody)
{
    const auto found = m_entries.find(softBody.id());
    if (found != m_entries.end()) {
        found->second.tune = true;
    }
}

void PhysicsSoftBodies::left(const SoftBody& softBody)
{
    const auto found = m_entries.find(softBody.id());
    if (found == m_entries.end()) {
        return;
    }
    destroy(found->second);
    releaseMesh(found->second);
    m_entries.erase(found);
}

std::vector<Mat4> PhysicsSoftBodies::jointWorlds(const Entry& entry) const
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

void PhysicsSoftBodies::build(Entry& entry)
{
    entry.dirty = false;
    entry.tune = false;
    const SoftBody& softBody = *entry.body;
    const Node3D& node = *nodeOf(softBody);
    std::optional<SoftBodyPlan> planned = planSoftBody(softBody, m_bindings);
    if (!planned || planned->rest.empty()) {
        releaseMesh(entry);

        return;
    }
    SoftBodyPlan& plan = *planned;
    const std::size_t count = plan.rest.size();
    // Прежние частицы остаются, если тело из тех же ресурсов и того же
    // размера: перестройка по новым значениям не сбрасывает его в позу покоя.
    const bool keep = entry.sources == plan.sources && entry.current.size() == count;
    const std::vector<Vec3> kept = keep ? entry.current : std::vector<Vec3>{};
    entry.sources = plan.sources;
    entry.layer = node.layer();
    entry.particleCount = count;
    entry.lines = plan.lines;
    entry.lineWidth = plan.lineWidth;
    entry.pose = plan.pose;
    entry.drawn = std::move(plan.drawn);
    entry.restDrawn = std::move(plan.restDrawn);
    entry.stale = true;

    // Частицы - в осях тела при создании (от origin), без поворота.
    const Mat4 nodeWorld = node.worldMatrix();
    const Vec3 origin = Vec3(nodeWorld[3]);
    std::vector<bool> kinematic(count, false);
    entry.pinned.assign(count, false);
    entry.air.assign(count, Vec3(0.0f));
    for (const SoftPin& pin : plan.pins) {
        kinematic[pin.vertex] = kinematic[pin.vertex] || pin.maxDistance <= 0.0f;
        entry.pinned[pin.vertex] = true;
    }
    JPH::Ref<JPH::SoftBodySharedSettings> settings = new JPH::SoftBodySharedSettings;
    settings->mVertices.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const Vec3 local = plan.rest[i] - origin;
        settings->mVertices.emplace_back(JPH::Float3(local.x, local.y, local.z), JPH::Float3(0.0f, 0.0f, 0.0f));
        settings->mVertices.back().mInvMass = kinematic[i] ? 0.0f : 1.0f / plan.masses[i];
    }
    if (!plan.faces.empty()) {
        for (const auto& face : plan.faces) {
            settings->AddFace(JPH::SoftBodySharedSettings::Face(face[0], face[1], face[2]));
        }
        const JPH::SoftBodySharedSettings::VertexAttributes attributes(
            plan.stretchCompliance,
            plan.shearCompliance,
            plan.bendCompliance,
            JPH::SoftBodySharedSettings::ELRAType::GeodesicDistance,
            plan.lraMultiplier
        );
        // Изгиб - расстоянием через вершину, а не углом между треугольниками:
        // угловой изгиб Jolt раскачивает ткань, перегнутую через острое
        // ребро (скатерть на ящике), и она не успокаивается.
        settings->CreateConstraints(&attributes, 1, JPH::SoftBodySharedSettings::EBendType::Distance);
    } else {
        for (const SoftEdge& edge : plan.edges) {
            settings->mEdgeConstraints.emplace_back(edge.a, edge.b, edge.compliance);
            settings->mEdgeConstraints.back().mRestLength = edge.restLength;
        }
        std::vector<float> distance;
        std::vector<std::uint32_t> from;
        pathsFromPins(plan, distance, from);
        for (std::uint32_t i = 0; i < count; ++i) {
            if (!kinematic[i] && distance[i] < std::numeric_limits<float>::max()) {
                settings->mLRAConstraints.emplace_back(from[i], i, distance[i] * plan.lraMultiplier);
            }
        }
    }

    // Обратная матрица привязки сначала возвращает частицу из осей тела в мир.
    entry.joints = plan.joints;
    entry.jointWorlds.clear();
    entry.jointWorlds = jointWorlds(entry);
    const Mat4 fromBody = glm::translate(Mat4(1.0f), origin);
    for (std::size_t joint = 0; joint < entry.joints.size(); ++joint) {
        settings->mInvBindMatrices.emplace_back(
            static_cast<JPH::uint32>(joint),
            toJolt(glm::inverse(entry.jointWorlds[joint]) * fromBody)
        );
    }
    for (const SoftPin& pin : plan.pins) {
        // Задний упор (back stop) Jolt не нужен: расстояние упора не меньше
        // наибольшего - упор выключен.
        JPH::SoftBodySharedSettings::Skinned skinned(pin.vertex, pin.maxDistance, FLT_MAX, 0.0f);
        skinned.mWeights[0] = JPH::SoftBodySharedSettings::SkinWeight(pin.joint, 1.0f);
        settings->mSkinnedConstraints.push_back(skinned);
    }
    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    settings->mMaterials = {
        m_materials.material(m_scene.services().resources(), physics.materialFor(softBody.material()))
    };
    settings->CalculateSkinnedConstraintNormals();
    settings->Optimize();

    JPH::SoftBodyCreationSettings
        creation(settings, JPH::RVec3(toJolt(origin)), JPH::Quat::sIdentity(), physicsObjectLayer(node.layer(), true));
    creation.mUserData = node.id();
    creation.mNumIterations = static_cast<JPH::uint32>(softBody.iterations());
    creation.mLinearDamping = softBody.damping();
    creation.mVertexRadius = plan.vertexRadius;
    creation.mFacesDoubleSided = plan.doubleSided;
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    entry.id = bodies.CreateAndAddSoftBody(creation, JPH::EActivation::Activate);
    if (entry.id.IsInvalid()) {
        log::error("Physics: no room for the soft body of '{}', the world is full", node.name());

        return;
    }
    m_bodies.addSoftBody(entry.id, node.id());
    if (!kept.empty()) {
        const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
        if (lock.Succeeded()) {
            const JPH::RMat44 toBody = lock.GetBody().GetCenterOfMassTransform().InversedRotationTranslation();
            auto& vertices = softOf(lock.GetBody()).GetVertices();
            for (std::size_t i = 0; i < count; ++i) {
                vertices[i].mPosition = toBody * toJolt(kept[i]);
            }
        }
    }
    entry.stepNode = nodeWorld;
    skin(entry, true);
    entry.current = particles(entry);
    entry.previous = entry.current;
    entry.frozen = false;
    entry.iterations = softBody.iterations();
    bound(entry);

    const EngineServices& services = m_scene.services();
    entry.ownsMesh = plan.ownMesh.id == 0;
    if (!entry.ownsMesh) {
        entry.runtimeMesh = plan.ownMesh;
    } else if (entry.runtimeMesh.id == 0 || !updateRuntimeMesh(services, entry.runtimeMesh, entry.drawn)) {
        entry.runtimeMesh = addRuntimeMesh(services, entry.drawn);
    }
    if (auto* drawing = rendererOf(softBody); drawing && entry.ownsMesh) {
        drawing->setRuntimeMesh(entry.runtimeMesh, std::string(softBody.typeName()));
    }
}

void PhysicsSoftBodies::destroy(Entry& entry)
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

void PhysicsSoftBodies::releaseMesh(Entry& entry)
{
    entry.current.clear();
    entry.previous.clear();
    if (entry.runtimeMesh.id == 0) {
        return;
    }
    // Чужой меш (верёвки) получает обратно позу покоя.
    if (!entry.ownsMesh) {
        updateRuntimeMesh(m_scene.services(), entry.runtimeMesh, entry.restDrawn);
        entry.runtimeMesh = {};

        return;
    }
    if (entry.body) {
        if (Node* node = entry.body->owner()) {
            auto* renderer = node->getComponent<MeshRenderer>();
            if (renderer && renderer->runtimeMesh() == entry.runtimeMesh) {
                renderer->setRuntimeMesh({}, {});
            }
        }
    }
    removeRuntimeMesh(m_scene.services(), entry.runtimeMesh);
    entry.runtimeMesh = {};
}

void PhysicsSoftBodies::configure(Entry& entry)
{
    entry.tune = false;
    const SoftBody& softBody = *entry.body;
    const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
    if (!lock.Succeeded()) {
        return;
    }
    JPH::Body& body = lock.GetBody();
    JPH::SoftBodyMotionProperties& soft = softOf(body);
    soft.SetLinearDamping(softBody.damping());
}

void PhysicsSoftBodies::skin(Entry& entry, bool twice)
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

std::vector<Vec3> PhysicsSoftBodies::particles(const Entry& entry) const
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

void PhysicsSoftBodies::sync()
{
    for (auto& [id, entry] : m_entries) {
        const SoftBody& softBody = *entry.body;
        const Node3D* node = nodeOf(softBody);
        const MeshRenderer* renderer = rendererOf(softBody);
        // Мягкое тело только в идущей сцене и в просмотре: в редактируемой -
        // меш как есть.
        if (!(m_scene.playing() || m_previews.contains(id)) || !node || !renderer || !softBody.activeAndEnabled()) {
            destroy(entry);
            releaseMesh(entry);
            continue;
        }
        const bool moved = softSourcesOf(softBody) != entry.sources;
        if (entry.id.IsInvalid() || entry.dirty || moved || entry.layer != node->layer()) {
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

void PhysicsSoftBodies::beforeStep(float stepSeconds)
{
    const float airDensity = physicsSettingsOf(m_scene.services()).airDensity();
    const WindSystem* wind = m_scene.system<WindSystem>();
    for (auto& [id, entry] : m_entries) {
        prepare(entry, stepSeconds, airDensity, wind);
    }
}

void PhysicsSoftBodies::prepare(Entry& entry, float stepSeconds, float airDensity, const WindSystem* wind)
{
    if (entry.id.IsInvalid()) {
        return;
    }
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    // Замершее тело стоит, даже если его задело тело или сдвинулся якорь.
    if (entry.frozen) {
        bodies.DeactivateBody(entry.id);

        return;
    }
    const SoftBody& softBody = *entry.body;
    m_filters[entry.id.GetIndexAndSequenceNumber()] = {softBody.collisionLayers(), softBody.collideWithCharacters()};
    entry.stepNode = nodeOf(softBody)->worldMatrix();
    std::vector<Mat4> worlds = jointWorlds(entry);
    // Сдвинутый якорь будит уснувшее тело: иначе его закреплённые частицы
    // остались бы на прежнем месте.
    if (worlds != entry.jointWorlds) {
        bodies.ActivateBody(entry.id);
    }
    entry.jointWorlds = std::move(worlds);
    skin(entry, false);
    blow(entry, stepSeconds, airDensity, wind);
}

void PhysicsSoftBodies::afterStep()
{
    for (auto& [id, entry] : m_entries) {
        collect(entry);
    }
}

void PhysicsSoftBodies::collect(Entry& entry)
{
    if (entry.id.IsInvalid()) {
        return;
    }
    entry.previous = entry.current;
    if (m_system.GetBodyInterface().IsActive(entry.id)) {
        entry.current = particles(entry);
        bound(entry);
    }
}

void PhysicsSoftBodies::preview(const SoftBody& body, bool on)
{
    if (on) {
        m_previews.insert(body.id());

        return;
    }
    if (m_previews.erase(body.id()) == 0) {
        return;
    }
    const auto found = m_entries.find(body.id());
    if (found != m_entries.end() && !m_scene.playing()) {
        destroy(found->second);
        releaseMesh(found->second);
    }
}

bool PhysicsSoftBodies::previewed(const SoftBody& body) const
{
    return m_previews.contains(body.id());
}

void PhysicsSoftBodies::stepPreviews(float deltaSeconds, float stepSeconds)
{
    if (m_previews.empty() || m_scene.playing() || stepSeconds <= 0.0f) {
        return;
    }
    // Долгий кадр редактора (окно было свёрнуто) не догоняется шагами.
    m_previewTime = std::min(m_previewTime + deltaSeconds, stepSeconds * static_cast<float>(kMaxPreviewSteps));
    const float airDensity = physicsSettingsOf(m_scene.services()).airDensity();
    const WindSystem* wind = m_scene.system<WindSystem>();
    while (m_previewTime >= stepSeconds) {
        m_previewTime -= stepSeconds;
        sync();
        for (auto& [id, entry] : m_entries) {
            if (entry.id.IsInvalid() || !m_previews.contains(id)) {
                continue;
            }
            prepare(entry, stepSeconds, airDensity, wind);
            if (!entry.frozen && m_system.GetBodyInterface().IsActive(entry.id)) {
                // Мир в редакторе не шагает: тело идёт своим шагом Jolt и
                // сталкивается с неподвижными телами сцены, не двигая их.
                const JPH::BodyLockWrite lock(m_system.GetBodyLockInterfaceNoLock(), entry.id);
                if (lock.Succeeded()) {
                    JPH::Body& body = lock.GetBody();
                    softOf(body).CustomUpdate(stepSeconds, body, m_system);
                }
            }
            collect(entry);
        }
    }
    interpolate(m_previewTime / stepSeconds);
}

void PhysicsSoftBodies::interpolate(float fraction)
{
    std::vector<Vec3> local;
    for (auto& [id, entry] : m_entries) {
        const Node3D* node = entry.body ? nodeOf(*entry.body) : nullptr;
        // Меш замершей ткани - в осях узла: он и так едет с ним.
        if (entry.id.IsInvalid() || entry.frozen || !node || entry.current.size() != entry.particleCount) {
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
        entry.pose(local, entry.drawn);
        updateRuntimeMesh(m_scene.services(), entry.runtimeMesh, entry.drawn);
        entry.drawnNode = nodeWorld;
        entry.stale = false;
    }
}

void PhysicsSoftBodies::carry(Entry& entry, const Mat4& shift)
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
    entry.stepNode = nodeOf(*entry.body)->worldMatrix();
    entry.jointWorlds = jointWorlds(entry);
    skin(entry, true);
    entry.current = particles(entry);
    entry.previous = entry.current;
    bound(entry);
}

void PhysicsSoftBodies::teleport(const SoftBody& softBody)
{
    const auto found = m_entries.find(softBody.id());
    const Node3D* node = nodeOf(softBody);
    if (found == m_entries.end() || found->second.id.IsInvalid() || !node) {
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

void PhysicsSoftBodies::addImpulse(const SoftBody& softBody, const Vec3& position, const Vec3& impulse, float radius)
{
    const Entry* entry = entryOf(softBody);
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

const PhysicsSoftBodies::Entry* PhysicsSoftBodies::entryOf(const SoftBody& softBody) const
{
    const auto found = m_entries.find(softBody.id());

    return found != m_entries.end() && !found->second.id.IsInvalid() ? &found->second : nullptr;
}

int PhysicsSoftBodies::vertexCount(const SoftBody& softBody) const
{
    const Entry* entry = entryOf(softBody);

    return entry ? static_cast<int>(entry->current.size()) : 0;
}

Vec3 PhysicsSoftBodies::vertexPosition(const SoftBody& softBody, int vertex) const
{
    const Entry* entry = entryOf(softBody);
    if (!entry || vertex < 0 || static_cast<std::size_t>(vertex) >= entry->current.size()) {
        return Vec3(0.0f);
    }

    const Vec3& position = entry->current[static_cast<std::size_t>(vertex)];
    if (!entry->frozen) {
        return position;
    }
    // Замершая ткань едет с узлом в последней позе.
    const Mat4 shift = nodeOf(*entry->body)->worldMatrix() * glm::inverse(entry->frozenNode);

    return transformPoint(shift, position);
}

bool PhysicsSoftBodies::frozen(const SoftBody& softBody) const
{
    const Entry* entry = entryOf(softBody);

    return !entry || entry->frozen;
}

int PhysicsSoftBodies::activeIterations(const SoftBody& softBody) const
{
    const Entry* entry = entryOf(softBody);

    return entry && !entry->frozen ? entry->iterations : 0;
}

void PhysicsSoftBodies::bound(Entry& entry)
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

void PhysicsSoftBodies::freeze(Entry& entry)
{
    entry.frozen = true;
    entry.frozenNode = nodeOf(*entry.body)->worldMatrix();
    entry.previous = entry.current;
    m_system.GetBodyInterface().DeactivateBody(entry.id);
}

void PhysicsSoftBodies::thaw(Entry& entry)
{
    entry.frozen = false;
    // Пока ткань стояла, узел мог уехать: частицы - туда же, что и меш.
    carry(entry, nodeOf(*entry.body)->worldMatrix() * glm::inverse(entry.frozenNode));
    m_system.GetBodyInterface().ActivateBody(entry.id);
}

void PhysicsSoftBodies::plan()
{
    const auto* render = m_scene.system<RenderSystem>();
    const Camera3D* camera = render ? render->mainCamera() : nullptr;
    const Vec3 eye = camera ? camera->worldPosition() : Vec3(0.0f);
    const Vec3 forward = camera ? camera->worldForward() : Vec3(0.0f);
    std::vector<Entry*> simulated;
    std::vector<ClothDemand> demands;
    for (auto& [id, entry] : m_entries) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        const SoftBody& softBody = *entry.body;
        const auto particles = static_cast<int>(entry.particleCount);
        if (particles > softBody.maxVertices()) {
            if (!entry.warnedSize) {
                entry.warnedSize = true;
                log::warn(
                    "Physics: softBody '{}' has {} particles, more than its maxVertices {}; it does not simulate",
                    softBody.owner()->name(),
                    particles,
                    softBody.maxVertices()
                );
            }
            entry.level = ClothLevel::Frozen;
            continue;
        }
        // Без камеры дальности нет: все ткани рядом.
        // Замершая ткань едет с узлом: её шар - туда же.
        const Vec3 center = entry.frozen ? transformPoint(
                                               nodeOf(softBody)->worldMatrix() * glm::inverse(entry.frozenNode),
                                               entry.center
                                           )
                                         : entry.center;
        const float distance = camera ? std::max(glm::length(center - eye) - entry.radius, 0.0f) : 0.0f;
        entry.level = clothLevelAt(entry.level, distance, softBody.simulateDistance(), softBody.reducedDistance());
        if (entry.level != ClothLevel::Frozen) {
            simulated.push_back(&entry);
            demands.push_back({particles, distance});
        }
    }
    const std::vector<bool> over = clothBudgetFreezes(demands, physicsSettingsOf(m_scene.services()).clothBudget());

    std::size_t next = 0;
    for (auto& [id, entry] : m_entries) {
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
        const SoftBody& softBody = *entry.body;
        const bool seen = !camera || insideViewCone(eye, forward, camera->fovDegrees(), entry.center, entry.radius);
        const int iterations = entry.level == ClothLevel::Full && seen ? softBody.iterations()
                                                                       : softBody.reducedIterations();
        if (iterations != entry.iterations) {
            entry.iterations = iterations;
            const JPH::BodyLockWrite lock(m_system.GetBodyLockInterface(), entry.id);
            if (lock.Succeeded()) {
                softOf(lock.GetBody()).SetNumIterations(static_cast<JPH::uint32>(iterations));
            }
        }
    }
}

void PhysicsSoftBodies::blow(Entry& entry, float stepSeconds, float airDensity, const WindSystem* wind)
{
    const SoftBody& softBody = *entry.body;
    const float drag = 0.5f * airDensity * softBody.dragCoefficient();
    const float lift = 0.5f * airDensity * softBody.liftCoefficient();
    if (drag <= 0.0f && lift <= 0.0f) {
        return;
    }
    const float influence = softBody.windInfluence();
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
        // Отрезок - цилиндр: сопротивление от части потока поперёк него.
        for (const auto& [first, second] : entry.lines) {
            const Vec3 along = fromJolt(vertices[second].mPosition - vertices[first].mPosition);
            const float length = glm::length(along);
            if (length <= math::kEpsilon || drag <= 0.0f) {
                continue;
            }
            const Vec3 axis = along / length;
            const Vec3 relative = (winds[first] + winds[second]) * 0.5f
                                  - fromJolt(vertices[first].mVelocity + vertices[second].mVelocity) * 0.5f;
            const Vec3 across = relative - axis * glm::dot(relative, axis);
            const Vec3 force = across * (drag * entry.lineWidth * length * glm::length(across));
            changes[first] += force * 0.5f;
            changes[second] += force * 0.5f;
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
            if (i < entry.air.size()) {
                entry.air[i] = change / stepSeconds;
            }
            blown = blown || length > kWakingSpeedChange;
        }
    }
    // Ветер будит уснувшую ткань.
    if (blown && !m_system.GetBodyInterface().IsActive(entry.id)) {
        m_system.GetBodyInterface().ActivateBody(entry.id);
    }
}

void PhysicsSoftBodies::drawDebug(DebugLines& lines) const
{
    const DebugPen free{kFreeParticleColor};
    const DebugPen pinned{kPinnedParticleColor};
    const DebugPen air{kAirColor};
    for (const auto& [id, entry] : m_entries) {
        if (entry.id.IsInvalid()) {
            continue;
        }
        for (std::size_t i = 0; i < entry.current.size(); ++i) {
            const Vec3& point = entry.current[i];
            const bool held = i < entry.pinned.size() && entry.pinned[i];
            lines.point(point, held ? kPinnedMarkSize : kParticleMarkSize, held ? pinned : free);
            if (i < entry.air.size() && glm::length(entry.air[i]) > kMinAirArrow) {
                lines.arrow(point, point + entry.air[i] * kAirArrowSeconds, air);
            }
        }
    }
}

std::size_t PhysicsSoftBodies::softBodyCount() const
{
    return static_cast<std::size_t>(std::ranges::count_if(m_entries, [](const auto& item) {
        return !item.second.id.IsInvalid();
    }));
}

JPH::SoftBodyValidateResult PhysicsSoftBodies::OnSoftBodyContactValidate(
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
