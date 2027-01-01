#include "yqlora/physics/SoftBodyPlan.hpp"

#include "yqlora/physics/Rope.hpp"
#include "yqlora/physics/RopeMesh.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/matrix.hpp>

namespace yqlora {

namespace {

// Сустав закреплённого конца: свой узел конца или узел верёвки (0).
std::uint32_t jointFor(const Rope& rope, const NodeRef& end, SoftBodyPlan& plan)
{
    const Scene* scene = rope.owner()->scene();
    if (end.id == 0 || end.id == rope.owner()->id() || !dynamic_cast<const Node3D*>(scene->find(end.id))) {
        return 0;
    }
    plan.joints.push_back(end.id);

    return static_cast<std::uint32_t>(plan.joints.size() - 1);
}

} // namespace

std::optional<SoftBodyPlan> planRope(const Rope& rope)
{
    const auto* node = dynamic_cast<const Node3D*>(rope.owner());
    if (!node || !node->scene() || rope.tubeMesh().id == 0) {
        return std::nullopt;
    }
    SoftBodyPlan plan;
    plan.rest = ropeRestPoints(rope);
    const auto count = static_cast<std::uint32_t>(plan.rest.size());
    const float segment = rope.length() / static_cast<float>(rope.segments());
    // Концу достаётся половина отрезка.
    plan.masses.assign(count, rope.massPerLength() * segment);
    plan.masses.front() *= 0.5f;
    plan.masses.back() *= 0.5f;
    const float stretch = softCompliance(rope.stretchStiffness());
    const float bend = optionalSoftCompliance(rope.bendStiffness());
    for (std::uint32_t i = 0; i + 1 < count; ++i) {
        plan.edges.push_back({i, i + 1, segment, stretch});
        plan.lines.push_back({i, i + 1});
    }
    // Изгиб - расстояние через частицу, как у ткани.
    if (rope.bendStiffness() > 0.0f) {
        for (std::uint32_t i = 0; i + 2 < count; ++i) {
            plan.edges.push_back({i, i + 2, 2.0f * segment, bend});
        }
    }
    plan.lraMultiplier = softLraMultiplier(rope.stretchStiffness());
    plan.lineWidth = 2.0f * rope.radius();
    plan.vertexRadius = rope.radius();

    plan.joints = {node->id()};
    if (rope.pinStart()) {
        plan.pins.push_back({0, jointFor(rope, rope.startNode(), plan), 0.0f});
    }
    if (rope.pinEnd()) {
        plan.pins.push_back({count - 1, jointFor(rope, rope.endNode(), plan), 0.0f});
    }

    const float radius = rope.radius();
    const int sides = rope.sides();
    const Mat4 toLocal = glm::inverse(node->worldMatrix());
    std::vector<Vec3> local;
    local.reserve(count);
    for (const Vec3& point : plan.rest) {
        local.push_back(Vec3(toLocal * Vec4(point, 1.0f)));
    }
    plan.restDrawn = ropeTube(local, radius, sides);
    plan.drawn = plan.restDrawn;
    plan.pose = [radius, sides](std::span<const Vec3> points, MeshData& drawn) {
        drawn = ropeTube(points, radius, sides);
    };
    plan.ownMesh = rope.tubeMesh();

    return plan;
}

} // namespace yqlora
