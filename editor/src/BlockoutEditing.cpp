#include "yqlora/editor/BlockoutEditing.hpp"

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/math/Euler.hpp"
#include "yqlora/math/Pose.hpp"
#include "yqlora/physics/MeshCollider.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/Scene.hpp"

#include <cmath>
#include <memory>
#include <string>

namespace yqlora::editor {

namespace {

// Ставит узел ребёнком корня сцены в мировом положении и повороте.
Node* addAtWorld(EditorSession& session, std::unique_ptr<Node3D> node, const Vec3& position, const Quat& rotation)
{
    Scene& scene = session.scene();
    scene.updateTransforms();
    const auto* parent = dynamic_cast<const Node3D*>(scene.root());
    const Mat4 parentWorld = parent ? parent->worldMatrix() : Mat4(1.0f);
    const Quat local = glm::inverse(poseOf(parentWorld).rotation) * rotation;
    node->transform().setPosition(parent ? parent->toLocal(position) : position);
    node->transform().setRotationDegrees(math::closestEulerDegrees(local, Vec3(0.0f)));

    return session.editing().addBranch(std::move(node), nullptr);
}

bool sizedKind(BlockoutKind kind)
{
    return kind == BlockoutKind::Box || kind == BlockoutKind::Ramp || kind == BlockoutKind::Wedge
           || kind == BlockoutKind::Stairs;
}

float snapped(float value, float step)
{
    return step > 0.0f ? std::round(value / step) * step : value;
}

} // namespace

std::unique_ptr<Node3D> makeBlockoutNode(BlockoutKind kind, const std::vector<ResourceRef>& materials)
{
    auto node = std::make_unique<Node3D>();
    node->setName(std::string(enumName(kind)));
    node->addComponent<MeshRenderer>().setMaterials(materials);
    node->addComponent<BlockoutShape>().setKind(kind);
    node->addComponent<MeshCollider>().setSource(MeshSource::Renderer);

    return node;
}

std::optional<HandleShape> blockoutHandleShape(const BlockoutShape& shape)
{
    if (!sizedKind(shape.kind())) {
        return std::nullopt;
    }
    const Vec3& size = shape.size();
    const float middle = shape.pivot() == BlockoutPivot::Bottom ? size.y * 0.5f : 0.0f;

    return HandleShape{.center = {0.0f, middle, 0.0f}, .halfExtents = size * 0.5f};
}

void applyBlockoutHandleShape(BlockoutShape& shape, const HandleShape& handles)
{
    const auto current = blockoutHandleShape(shape);
    auto* node = dynamic_cast<Node3D*>(shape.owner());
    if (!current || !node) {
        return;
    }
    shape.setSize(handles.halfExtents * 2.0f);
    // Новая середина в осях узла, а узел у фигуры - не в середине: узел
    // едет на её сдвиг (с поворотом и масштабом узла), и сама фигура тоже.
    const Vec3 middleShift = handles.center - blockoutHandleShape(shape)->center;
    const Vec3 worldShift = Mat3(node->worldMatrix()) * middleShift;
    node->setWorldPosition(node->worldPosition() + worldShift);
}

Node* extrudeBlockout(EditorSession& session, BlockoutShape& source, const ShapeHandle& handle, float length)
{
    const auto start = blockoutHandleShape(source);
    auto* node = dynamic_cast<Node3D*>(source.owner());
    if (!start || !node || length < kMinBlockoutSize) {
        return nullptr;
    }
    Vec3 size = start->halfExtents * 2.0f;
    size[handle.axis] = length;
    const Vec3 face = handlePosition(*start, handle);
    const Vec3 middle = face + handleDirection(*start, handle) * (length * 0.5f);
    // Новая коробка стоит низом на своей нижней грани, в осях узла source.
    const Vec3 base = middle - Vec3(0.0f, size.y * 0.5f, 0.0f);

    const auto* renderer = node->getComponent<MeshRenderer>();
    auto box = makeBlockoutNode(BlockoutKind::Box, renderer ? renderer->materials() : std::vector<ResourceRef>{});
    box->getComponent<BlockoutShape>()->setSize(size);
    box->transform().setScale(node->transform().scale());
    const Mat4& world = node->worldMatrix();

    return addAtWorld(session, std::move(box), Vec3(world * Vec4(base, 1.0f)), poseOf(world).rotation);
}

BlockDraft blockDraft(const Vec3& from, const Vec3& to, const Vec3& normal, float height, float gridStep)
{
    constexpr float kHorizontal = 0.999f;
    const Vec3 up = glm::normalize(normal);
    const Vec3 across = std::abs(up.y) > kHorizontal ? Vec3(1.0f, 0.0f, 0.0f)
                                                     : glm::normalize(glm::cross(math::kWorldUp, up));
    const Vec3 along = glm::cross(across, up);
    // Координаты на плоскости - от начала мира, чтобы сетка совпадала со
    // всей сценой; высота - от плоскости.
    const auto planar = [&](const Vec3& point) {
        return Vec2(snapped(glm::dot(point, across), gridStep), snapped(glm::dot(point, along), gridStep));
    };
    const Vec2 a = planar(from);
    const Vec2 b = planar(to);
    const Vec2 low = glm::min(a, b);
    const Vec2 high = glm::max(a, b);
    const float offset = glm::dot(from, up);
    float lift = snapped(height, gridStep);
    const Vec2 middle = (low + high) * 0.5f;

    BlockDraft draft;
    draft.size = {
        std::max(high.x - low.x, kMinBlockoutSize),
        std::max(std::abs(lift), kMinBlockoutSize),
        std::max(high.y - low.y, kMinBlockoutSize),
    };
    // Вниз от поверхности - блок уходит в неё, основание внизу блока.
    const float baseHeight = lift < 0.0f ? offset + lift : offset;
    draft.position = across * middle.x + along * middle.y + up * baseHeight;
    draft.rotation = glm::quat_cast(Mat3(across, up, along));

    return draft;
}

Node* createBlock(EditorSession& session, const BlockDraft& draft, ResourceId material)
{
    auto box = makeBlockoutNode(BlockoutKind::Box, {{material}});
    box->getComponent<BlockoutShape>()->setSize(draft.size);

    return addAtWorld(session, std::move(box), draft.position, draft.rotation);
}

Node* createWall(
    EditorSession& session,
    std::span<const Vec3> points,
    bool closed,
    float height,
    float thickness,
    ResourceId material
)
{
    if (points.size() < 2) {
        return nullptr;
    }
    Scene& scene = session.scene();
    scene.updateTransforms();
    const auto* parent = dynamic_cast<const Node3D*>(scene.root());
    const auto local = [&](const Vec3& point) {
        return parent ? parent->toLocal(point) : point;
    };
    const Vec3 origin = local(points.front());
    std::vector<Vec2> ground;
    for (const Vec3& point : points) {
        const Vec3 offset = local(point) - origin;
        ground.emplace_back(offset.x, offset.z);
    }
    auto wall = makeBlockoutNode(BlockoutKind::Wall, {{material}});
    auto* shape = wall->getComponent<BlockoutShape>();
    shape->setPoints(ground);
    shape->setClosed(closed);
    shape->setHeight(height);
    shape->setThickness(thickness);
    wall->transform().setPosition(origin);

    return session.editing().addBranch(std::move(wall), nullptr);
}

} // namespace yqlora::editor
