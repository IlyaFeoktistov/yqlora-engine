#include "yqlora/blockout/BlockoutShape.hpp"

#include "yqlora/blockout/BlockoutMeshes.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/RuntimeMeshes.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <algorithm>

namespace yqlora {

namespace {

// Так инспектор подписывает, кто задал меш рендерера.
constexpr char kMeshOwner[] = "BlockoutShape";

} // namespace

void BlockoutShape::setKind(BlockoutKind kind)
{
    m_kind = kind;
    rebuild();
}

void BlockoutShape::setPivot(BlockoutPivot pivot)
{
    m_pivot = pivot;
    rebuild();
}

void BlockoutShape::setSize(const Vec3& size)
{
    m_size = glm::max(size, Vec3(kMinBlockoutSize));
    rebuild();
}

void BlockoutShape::setSteps(int steps)
{
    m_steps = std::max(steps, 1);
    rebuild();
}

void BlockoutShape::setClosedSides(bool closed)
{
    m_closedSides = closed;
    rebuild();
}

void BlockoutShape::setRadius(float radius)
{
    m_radius = std::max(radius, kMinBlockoutSize);
    rebuild();
}

void BlockoutShape::setHeight(float height)
{
    m_height = std::max(height, kMinBlockoutSize);
    rebuild();
}

void BlockoutShape::setSegments(int segments)
{
    m_segments = std::max(segments, kMinBlockoutSegments);
    rebuild();
}

void BlockoutShape::setThickness(float thickness)
{
    m_thickness = std::max(thickness, kMinBlockoutSize);
    rebuild();
}

void BlockoutShape::setOpeningSize(const Vec2& size)
{
    m_openingSize = glm::max(size, Vec2(kMinBlockoutSize));
    rebuild();
}

void BlockoutShape::setOpeningOffset(const Vec2& offset)
{
    m_openingOffset = offset;
    rebuild();
}

void BlockoutShape::setPoints(const std::vector<Vec2>& points)
{
    m_points = points;
    rebuild();
}

void BlockoutShape::setClosed(bool closed)
{
    m_closed = closed;
    rebuild();
}

Vec3 BlockoutShape::boundsMin() const
{
    return buildBlockoutMesh(*this).bounds.min;
}

Vec3 BlockoutShape::boundsMax() const
{
    return buildBlockoutMesh(*this).bounds.max;
}

void BlockoutShape::onEnterScene()
{
    rebuild();
}

void BlockoutShape::onExitScene()
{
    release();
}

void BlockoutShape::rebuild()
{
    // Вне сцены меш не нужен: его построит вход в сцену.
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    auto* renderer = owner() ? owner()->getComponent<MeshRenderer>() : nullptr;
    if (!scene || !renderer) {
        return;
    }
    MeshData data = buildBlockoutMesh(*this);
    if (m_mesh.id == 0 || !updateRuntimeMesh(scene->services(), m_mesh, data)) {
        m_mesh = addRuntimeMesh(scene->services(), std::move(data));
    }
    renderer->setRuntimeMesh(m_mesh, kMeshOwner);
}

void BlockoutShape::release()
{
    const Scene* scene = owner() ? owner()->scene() : nullptr;
    if (m_mesh.id == 0 || !scene) {
        return;
    }
    if (auto* renderer = owner()->getComponent<MeshRenderer>(); renderer && renderer->runtimeMesh() == m_mesh) {
        renderer->setRuntimeMesh({}, {});
    }
    removeRuntimeMesh(scene->services(), m_mesh);
    m_mesh = {};
}

} // namespace yqlora
