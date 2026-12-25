#include "yqlora/audio/AudioOcclusion.hpp"

#include "yqlora/audio/AcousticMaterial.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/physics/Collider.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/physics/PhysicsSettings.hpp"
#include "yqlora/physics/PhysicsWorld.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/geometric.hpp>

#include <cmath>
#include <numbers>
#include <optional>

namespace yqlora {

namespace {

// Луч, дошедший до цели раньше на эту долю метра, всё ещё считается
// дошедшим: точка источника может лежать на самой поверхности.
constexpr float kReachTolerance = 0.01f;
// Луч почти вертикален - поперечные оси строятся от взгляда мира, а не от верха.
constexpr float kNearlyVertical = 0.9f;

// node - это target или его предок.
bool isSelfOrAncestor(const Node* node, const Node* target)
{
    for (const Node* step = target; step; step = step->parent()) {
        if (step == node) {
            return true;
        }
    }

    return false;
}

class Tracer {
public:
    Tracer(Scene& scene, PhysicsWorld& physics, const OcclusionQuery& query)
        : m_scene(scene)
        , m_physics(physics)
        , m_query(query)
        , m_source(scene.find(NodeRef{query.sourceNode}))
        , m_listener(scene.find(NodeRef{query.listenerNode}))
        , m_ignore(scene.find(NodeRef{query.listenerIgnore}))
    {
    }

    // Пропускание стен на луче к target; nullopt - луч открыт.
    std::optional<AcousticBands> blockedBy(const Vec3& target) const
    {
        const Vec3 path = target - m_query.listener;
        const float length = glm::length(path);
        if (length < math::kEpsilon) {
            return std::nullopt;
        }
        const QueryFilter filter{.mask = m_query.layers, .includeTriggers = false, .ignore = {}};
        std::optional<AcousticBands> passed;
        for (const RaycastHit& hit : m_physics.raycastAll(m_query.listener, path / length, length, filter)) {
            if (hit.distance >= length - kReachTolerance) {
                break;
            }
            const Node* node = m_scene.find(hit.node);
            if (!node || isSelfOrAncestor(node, m_source) || isSelfOrAncestor(node, m_listener)
                || isSelfOrAncestor(node, m_ignore)) {
                continue;
            }
            const AcousticMaterial material = materialOf(hit);
            if (!passed) {
                passed = AcousticBands{1.0f, 1.0f, 1.0f};
            }
            for (std::size_t band = 0; band < kAcousticBands; ++band) {
                (*passed)[band] *= material.transmission[band];
            }
        }

        return passed;
    }

private:
    AcousticMaterial materialOf(const RaycastHit& hit) const
    {
        const EngineServices& services = m_scene.services();
        const Collider* collider = m_scene.find(hit.collider);
        const ResourceId id = physicsSettingsOf(services).materialFor(
            collider ? collider->material() : Ref<PhysicsMaterialData>{}
        );
        const PhysicsMaterialData* data = services.resources().find<PhysicsMaterialData>(id);

        return acousticMaterialOf(data ? *data : PhysicsMaterialData{});
    }

    Scene& m_scene;
    PhysicsWorld& m_physics;
    const OcclusionQuery& m_query;
    const Node* m_source;
    const Node* m_listener;
    const Node* m_ignore;
};

} // namespace

AcousticPath traceAcousticPath(Scene& scene, const OcclusionQuery& query)
{
    PhysicsWorld* physics = scene.system<PhysicsWorld>();
    if (!physics) {
        return {};
    }
    const Tracer tracer(scene, *physics, query);
    const Vec3 toSource = query.source - query.listener;
    const float length = glm::length(toSource);
    const Vec3 axis = length > math::kEpsilon ? toSource / length : Vec3(0.0f, 0.0f, -1.0f);
    // Две оси поперёк луча: круг точек края источника.
    const Vec3 helper = std::abs(axis.y) < kNearlyVertical ? math::kWorldUp : math::kWorldForward;
    const Vec3 side = glm::normalize(glm::cross(axis, helper));
    const Vec3 lift = glm::cross(side, axis);

    AcousticPath path;
    int open = 0;
    std::optional<AcousticBands> transmission = tracer.blockedBy(query.source);
    open += transmission ? 0 : 1;
    constexpr int kEdgeRays = kOcclusionRays - 1;
    for (int i = 0; i < kEdgeRays; ++i) {
        const float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / kEdgeRays;
        const Vec3 edge = query.source + (side * std::cos(angle) + lift * std::sin(angle)) * query.radius;
        const auto blocked = tracer.blockedBy(edge);
        open += blocked ? 0 : 1;
        if (blocked && !transmission) {
            transmission = blocked;
        }
    }
    path.occlusion = static_cast<float>(open) / kOcclusionRays;
    if (transmission) {
        path.transmission = *transmission;
    }

    return path;
}

} // namespace yqlora
