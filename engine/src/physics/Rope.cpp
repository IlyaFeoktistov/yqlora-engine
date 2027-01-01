#include "yqlora/physics/Rope.hpp"

#include "yqlora/physics/PhysicsWorldAccess.hpp"
#include "yqlora/physics/RopeMesh.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/RuntimeMeshes.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <glm/matrix.hpp>

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

// Так называется хозяин меша из кода в инспекторе MeshRenderer.
constexpr char kMeshOwner[] = "Rope";

} // namespace

void Rope::setLength(float length)
{
    m_length = std::max(length, kMinRopeSize);
    reshaped();
}

void Rope::setSegments(int segments)
{
    m_segments = std::clamp(segments, kMinRopeSegments, kMaxRopeSegments);
    reshaped();
}

void Rope::setRadius(float radius)
{
    m_radius = std::max(radius, kMinRopeSize);
    reshaped();
}

void Rope::setSides(int sides)
{
    m_sides = std::clamp(sides, kMinRopeSides, kMaxRopeSides);
    reshaped();
}

void Rope::setMassPerLength(float mass)
{
    m_massPerLength = std::max(mass, kMinSoftBodyMass);
    changed();
}

void Rope::setPinStart(bool pinned)
{
    m_pinStart = pinned;
    reshaped();
}

void Rope::setPinEnd(bool pinned)
{
    m_pinEnd = pinned;
    reshaped();
}

void Rope::setStartNode(const NodeRef& node)
{
    m_startNode = node;
    reshaped();
}

void Rope::setEndNode(const NodeRef& node)
{
    m_endNode = node;
    reshaped();
}

void Rope::setEndPosition(const Vec3& position)
{
    m_endPosition = position;
    reshaped();
}

Vec3 Rope::point(float t) const
{
    const int count = vertexCount();
    if (count == 0) {
        return pointAlong(ropeRestPoints(*this), t);
    }
    std::vector<Vec3> points;
    points.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        points.push_back(vertexPosition(i));
    }

    return pointAlong(points, t);
}

void Rope::reshaped()
{
    // Идущая верёвка перестроит мягкое тело и сама нарисует трубку по частицам.
    changed();
    drawRest();
}

void Rope::onEnterScene()
{
    drawRest();
    SoftBody::onEnterScene();
}

void Rope::onExitScene()
{
    SoftBody::onExitScene();
    releaseTube();
}

// TODO: поза покоя рисуется при входе в сцену и при смене свойств; узлы
// концов, сдвинутые в редакторе, видны в ней после следующей смены.
void Rope::drawRest()
{
    auto* node = dynamic_cast<Node3D*>(owner());
    Scene* scene = node ? node->scene() : nullptr;
    auto* renderer = node ? node->getComponent<MeshRenderer>() : nullptr;
    if (!scene || !renderer) {
        return;
    }
    std::vector<Vec3> points = ropeRestPoints(*this);
    const Mat4 toLocal = glm::inverse(node->worldMatrix());
    for (Vec3& point : points) {
        point = Vec3(toLocal * Vec4(point, 1.0f));
    }
    MeshData tube = ropeTube(points, m_radius, m_sides);
    if (m_tube.id == 0 || !updateRuntimeMesh(scene->services(), m_tube, tube)) {
        m_tube = addRuntimeMesh(scene->services(), std::move(tube));
    }
    renderer->setRuntimeMesh(m_tube, kMeshOwner);
}

void Rope::releaseTube()
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (m_tube.id == 0 || !scene) {
        return;
    }
    if (auto* renderer = owner()->getComponent<MeshRenderer>(); renderer && renderer->runtimeMesh() == m_tube) {
        renderer->setRuntimeMesh({}, {});
    }
    removeRuntimeMesh(scene->services(), m_tube);
    m_tube = {};
}

} // namespace yqlora
