#include <Jolt/Jolt.h>

#include "yqlora/physics/PhysicsFoliage.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/foliage/Foliage.hpp"
#include "yqlora/foliage/FoliageSystem.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/JoltMath.hpp"
#include "yqlora/physics/JoltShapes.hpp"
#include "yqlora/physics/MeshShapeCache.hpp"
#include "yqlora/physics/PhysicsBodies.hpp"
#include "yqlora/physics/PhysicsLayers.hpp"
#include "yqlora/physics/PhysicsMaterialCache.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <cstring>
#include <span>
#include <unordered_set>

namespace yqlora {

namespace {

// Смешивание FNV-1a: ключи содержимого ячеек и узлов.
constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

class ContentHash {
public:
    template <typename T>
    void add(const T& value)
    {
        const auto* bytes = reinterpret_cast<const unsigned char*>(&value);
        for (std::size_t i = 0; i < sizeof(T); ++i) {
            m_hash = (m_hash ^ bytes[i]) * kFnvPrime;
        }
    }

    std::uint64_t value() const
    {
        return m_hash;
    }

private:
    std::uint64_t m_hash = kFnvOffset;
};

int cellOf(float coordinate)
{
    return static_cast<int>(std::floor(coordinate / kFoliageCell));
}

} // namespace

PhysicsFoliage::PhysicsFoliage(
    Scene& scene,
    JPH::PhysicsSystem& system,
    PhysicsBodies& bodies,
    MeshShapeCache& meshShapes,
    PhysicsMaterialCache& materials
)
    : m_scene(scene)
    , m_system(system)
    , m_bodies(bodies)
    , m_meshShapes(meshShapes)
    , m_materials(materials)
    , m_resources(scene.services().resources())
{
}

PhysicsFoliage::~PhysicsFoliage()
{
    for (auto& [foliage, entry] : m_entries) {
        for (auto& [key, cell] : entry.cells) {
            destroy(cell);
        }
    }
}

std::size_t PhysicsFoliage::bodyCount() const
{
    std::size_t count = 0;
    for (const auto& [foliage, entry] : m_entries) {
        count += entry.cells.size();
    }

    return count;
}

void PhysicsFoliage::destroy(Cell& cell)
{
    if (cell.id.IsInvalid()) {
        return;
    }
    m_bodies.removeFoliageBody(cell.id);
    JPH::BodyInterface& bodies = m_system.GetBodyInterface();
    bodies.RemoveBody(cell.id);
    bodies.DestroyBody(cell.id);
    cell.id = JPH::BodyID();
}

void PhysicsFoliage::sync()
{
    const FoliageSystem* system = m_scene.system<FoliageSystem>();
    std::unordered_set<ComponentId> seen;
    for (Foliage* foliage : m_scene.components<Foliage>()) {
        const auto* node = dynamic_cast<const Node3D*>(foliage->owner());
        if (!system || !node || !foliage->activeAndEnabled()) {
            continue;
        }
        seen.insert(foliage->id());
        // Ключ узла: правки экземпляров, место узла и перечитанные префабы видов.
        ContentHash key;
        key.add(foliage->revision());
        key.add(foliage->data.id);
        key.add(node->worldMatrix());
        key.add(node->layer());
        if (const FoliageData* data = foliage->current()) {
            for (const FoliageKind& kind : data->kinds) {
                key.add(system->parts(kind.prefab.id).source);
            }
        }
        Entry& entry = m_entries[foliage->id()];
        if (entry.revision != key.value()) {
            entry.revision = key.value();
            rebuild(foliage->id(), entry);
        }
    }
    for (auto it = m_entries.begin(); it != m_entries.end();) {
        if (seen.contains(it->first)) {
            ++it;
            continue;
        }
        for (auto& [key, cell] : it->second.cells) {
            destroy(cell);
        }
        it = m_entries.erase(it);
    }
}

void PhysicsFoliage::rebuild(ComponentId id, Entry& entry)
{
    Foliage* foliage = nullptr;
    for (Foliage* each : m_scene.components<Foliage>()) {
        if (each->id() == id) {
            foliage = each;
        }
    }
    const FoliageSystem* system = m_scene.system<FoliageSystem>();
    const auto* node = foliage ? dynamic_cast<const Node3D*>(foliage->owner()) : nullptr;
    const FoliageData* data = foliage ? foliage->current() : nullptr;
    if (!system || !node || !data) {
        for (auto& [key, cell] : entry.cells) {
            destroy(cell);
        }
        entry.cells.clear();

        return;
    }
    const Mat4& nodeWorld = node->worldMatrix();
    // Места экземпляров в мире и их ячейки.
    std::vector<Mat4> placed(data->instances.size());
    std::map<CellKey, std::vector<std::uint32_t>> groups;
    for (std::size_t i = 0; i < data->instances.size(); ++i) {
        const FoliageInstance& instance = data->instances[i];
        placed[i] = glm::scale(
            glm::translate(nodeWorld, instance.position) * glm::mat4_cast(instance.rotation),
            Vec3(instance.scale)
        );
        if (system->parts(data->kinds[instance.kind].prefab.id).colliders.empty()) {
            continue;
        }
        groups[{cellOf(placed[i][3].x), cellOf(placed[i][3].z)}].push_back(static_cast<std::uint32_t>(i));
    }

    const PhysicsSettings& physics = physicsSettingsOf(m_scene.services());
    const MeshShapeSource meshes = [&](ResourceId mesh, bool convex, const JPH::PhysicsMaterial* material) {
        return m_meshShapes.shape(m_resources, mesh, convex, material);
    };
    JPH::BodyInterface& interface = m_system.GetBodyInterface();
    std::map<CellKey, Cell> cells;
    for (const auto& [key, members] : groups) {
        // Номер экземпляра по номеру части формы и ключ содержимого ячейки.
        std::vector<std::uint32_t> instances;
        ContentHash content;
        for (const std::uint32_t index : members) {
            content.add(placed[index]);
            content.add(data->instances[index].kind);
            content.add(system->parts(data->kinds[data->instances[index].kind].prefab.id).source);
            for (std::size_t c = 0;
                 c < system->parts(data->kinds[data->instances[index].kind].prefab.id).colliders.size();
                 ++c) {
                instances.push_back(index);
            }
        }
        const auto old = entry.cells.find(key);
        if (old != entry.cells.end() && old->second.content == content.value() && !old->second.id.IsInvalid()) {
            m_bodies.setFoliageInstances(old->second.id, std::move(instances));
            cells[key] = old->second;
            entry.cells.erase(old);
            continue;
        }
        // Тело - в середине ячейки: фигуры в его осях остаются с малыми числами.
        const Vec3 center(
            (static_cast<float>(key.first) + 0.5f) * kFoliageCell,
            nodeWorld[3].y,
            (static_cast<float>(key.second) + 0.5f) * kFoliageCell
        );
        const Mat4 toBody = glm::translate(Mat4(1.0f), -center);
        std::vector<PlacedShape> shapes;
        for (const std::uint32_t index : members) {
            for (const FoliageParts::Collider& collider :
                 system->parts(data->kinds[data->instances[index].kind].prefab.id).colliders) {
                const Mat4 local = toBody * placed[index] * collider.local;
                const Pose place = poseOf(local);
                const Vec3 scale = axisScaleOf(local);
                PlacedShape shape{
                    .shape = collider.shape,
                    .part = static_cast<std::uint32_t>(shapes.size()),
                    .material = m_materials.material(m_resources, physics.materialFor(collider.material)),
                    .position = place.position,
                    .rotation = place.rotation,
                };
                if (std::holds_alternative<MeshShape>(collider.shape)) {
                    shape.scale = scale;
                } else {
                    bool uniformLost = false;
                    shape.shape = scaledShape(collider.shape, scale, uniformLost);
                }
                shapes.push_back(std::move(shape));
            }
        }
        if (old != entry.cells.end()) {
            destroy(old->second);
            entry.cells.erase(old);
        }
        const BodyShape body = joltBodyShape(shapes, meshes);
        JPH::BodyCreationSettings settings(
            body.shape,
            toJolt(center),
            JPH::Quat::sIdentity(),
            JPH::EMotionType::Static,
            physicsObjectLayer(node->layer(), false)
        );
        settings.mUserData = node->id();
        const JPH::BodyID created = interface.CreateAndAddBody(settings, JPH::EActivation::DontActivate);
        if (created.IsInvalid()) {
            log::error("Physics: no room for the foliage of node '{}', the world is full", node->name());
            continue;
        }
        m_bodies.addFoliageBody(created, node->id(), std::move(instances));
        cells[key] = {.id = created, .content = content.value()};
    }
    // Ячейки, где экземпляров больше нет.
    for (auto& [key, cell] : entry.cells) {
        destroy(cell);
    }
    entry.cells = std::move(cells);
}

} // namespace yqlora
