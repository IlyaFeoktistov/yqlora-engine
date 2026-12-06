#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/blockout/BlockoutShape.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/BlockoutEditing.hpp>
#include <yqlora/editor/ComponentSnapshot.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/SceneEditing.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/MeshCollider.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

struct Fixture {
    Fixture()
    {
        session.editing().createNode(*registry.find("Node3D"), nullptr);
    }

    // Коробка блокаута size с низом в bottom мира.
    BlockoutShape& box(const Vec3& bottom, const Vec3& size)
    {
        BlockDraft draft;
        draft.position = bottom;
        draft.size = size;
        Node* node = createBlock(session, draft, builtin::kBlockoutOrangeMaterial);
        REQUIRE(node);

        return *node->getComponent<BlockoutShape>();
    }

    // Границы фигуры в мире (узел без поворота и масштаба).
    std::pair<Vec3, Vec3> worldBounds(const BlockoutShape& shape)
    {
        session.scene().updateTransforms();
        const Vec3 at = static_cast<const Node3D&>(*shape.owner()).worldPosition();

        return {at + shape.boundsMin(), at + shape.boundsMax()};
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
};

bool near(const Vec3& a, const Vec3& b)
{
    return glm::length(a - b) < 1e-4f;
}

} // namespace

TEST_CASE("Blockout tool: a block from two points and a height lies on the grid")
{
    const BlockDraft draft = blockDraft({2.7f, 0.0f, 0.2f}, {0.3f, 0.0f, 1.9f}, {0.0f, 1.0f, 0.0f}, 1.4f, 1.0f);
    CHECK(near(draft.size, {3.0f, 1.0f, 2.0f}));
    CHECK(near(draft.position, {1.5f, 0.0f, 1.0f}));
    CHECK(glm::length(Vec3(glm::eulerAngles(draft.rotation))) < 1e-4f);

    // Без сетки - как нарисовали; вниз от поверхности - основание внизу.
    const BlockDraft down = blockDraft({0.0f, 2.0f, 0.0f}, {1.0f, 2.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, -0.5f, 0.0f);
    CHECK(down.size.y == doctest::Approx(0.5f));
    CHECK(down.position.y == doctest::Approx(1.5f));

    // На стене (нормаль +X) основание - на её плоскости, высота - вдоль X.
    const BlockDraft wall = blockDraft({3.0f, 0.0f, 0.0f}, {3.0f, 2.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, 0.5f, 0.0f);
    CHECK(wall.size.y == doctest::Approx(0.5f));
    CHECK(near(wall.rotation * Vec3(0.0f, 1.0f, 0.0f), {1.0f, 0.0f, 0.0f}));
    CHECK(wall.position.x == doctest::Approx(3.0f));
}

TEST_CASE_FIXTURE(Fixture, "Blockout tool: a drawn block is a box with that base and height, one undo step")
{
    const BlockDraft draft = blockDraft({0.3f, 0.0f, 0.2f}, {2.7f, 0.0f, 1.9f}, {0.0f, 1.0f, 0.0f}, 1.4f, 1.0f);
    Node* node = createBlock(session, draft, builtin::kBlockoutOrangeMaterial);
    REQUIRE(node);
    CHECK(session.selectedNode() == node);
    const auto& shape = *node->getComponent<BlockoutShape>();
    const auto [low, high] = worldBounds(shape);
    CHECK(near(low, {0.0f, 0.0f, 0.0f}));
    CHECK(near(high, {3.0f, 1.0f, 2.0f}));
    CHECK(node->getComponent<MeshRenderer>()->material(0).id == builtin::kBlockoutOrangeMaterial);
    CHECK(node->getComponent<MeshCollider>()->source() == MeshSource::Renderer);
    const NodeId id = node->id();
    REQUIRE(session.undo());
    CHECK(session.scene().find(id) == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "Blockout tool: a wall of three clicks is one shape with three points, one undo step")
{
    const Vec3 clicks[] = {{1.0f, 0.0f, 1.0f}, {5.0f, 0.0f, 1.0f}, {5.0f, 0.0f, 4.0f}};
    const std::size_t before = session.scene().root()->children().size();
    Node* node = createWall(session, clicks, false, 3.0f, 0.2f, builtin::kBlockoutWallMaterial);
    REQUIRE(node);
    CHECK(session.scene().root()->children().size() == before + 1);
    const auto& shape = *node->getComponent<BlockoutShape>();
    CHECK(shape.kind() == BlockoutKind::Wall);
    REQUIRE(shape.points().size() == 3);
    CHECK(shape.points()[2] == Vec2(4.0f, 3.0f));
    session.scene().updateTransforms();
    CHECK(near(static_cast<Node3D&>(*node).worldPosition(), clicks[0]));
    REQUIRE(session.undo());
    CHECK(session.scene().root()->children().size() == before);
}

TEST_CASE_FIXTURE(Fixture, "Blockout handles: dragging a face leaves the opposite one in place, one undo step")
{
    BlockoutShape& shape = box({5.0f, 0.0f, 0.0f}, {2.0f, 1.0f, 1.0f});
    auto& node = static_cast<Node3D&>(*shape.owner());
    const auto start = blockoutHandleShape(shape);
    REQUIRE(start);
    for (const ShapeHandle handle : {ShapeHandle{0, 1.0f}, ShapeHandle{0, -1.0f}, ShapeHandle{1, -1.0f}}) {
        CAPTURE(handle.axis);
        CAPTURE(handle.side);
        const auto [lowBefore, highBefore] = worldBounds(shape);
        const ComponentSnapshot snapshot(session.registry(), shape);
        const TransformValues nodeBefore = node.transform().values();
        applyBlockoutHandleShape(shape, dragShapeHandle(*blockoutHandleShape(shape), handle, 1.0f, {}));
        const auto [low, high] = worldBounds(shape);
        // Утянутая грань ушла на 1 м наружу, противоположная стоит.
        const Vec3 outward = Vec3(handle.axis == 0, handle.axis == 1, handle.axis == 2) * handle.side;
        if (handle.side > 0.0f) {
            CHECK(near(low, lowBefore));
            CHECK(near(high, highBefore + outward));
        } else {
            CHECK(near(high, highBefore));
            CHECK(near(low, lowBefore + outward));
        }
        REQUIRE(session.editing().commitComponentEdit(shape, snapshot, node, nodeBefore));
        CHECK(near(worldBounds(shape).first, low));
    }
    // Одна отмена возвращает и размер, и место последней правки.
    const Vec3 size = shape.size();
    REQUIRE(session.undo());
    CHECK(shape.size().y == doctest::Approx(size.y - 1.0f));
    CHECK(worldBounds(shape).first.y == doctest::Approx(0.0f));
    CHECK(start->halfExtents.x == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "Blockout handles: extruding grows a box flush with the face, as long as the drag")
{
    BlockoutShape& source = box({0.0f, 0.0f, 0.0f}, {2.0f, 1.0f, 1.0f});
    Node* grown = extrudeBlockout(session, source, ShapeHandle{0, 1.0f}, 3.0f);
    REQUIRE(grown);
    CHECK(session.selectedNode() == grown);
    const auto& box = *grown->getComponent<BlockoutShape>();
    CHECK(near(box.size(), {3.0f, 1.0f, 1.0f}));
    const auto [low, high] = worldBounds(box);
    CHECK(near(low, {1.0f, 0.0f, -0.5f}));
    CHECK(near(high, {4.0f, 1.0f, 0.5f}));
    CHECK(grown->getComponent<MeshRenderer>()->material(0).id == builtin::kBlockoutOrangeMaterial);
    CHECK(extrudeBlockout(session, source, ShapeHandle{1, 1.0f}, 0.0f) == nullptr);

    const NodeId id = grown->id();
    REQUIRE(session.undo());
    CHECK(session.scene().find(id) == nullptr);
}

TEST_CASE_FIXTURE(
    Fixture,
    "Blockout tool: a dropped material goes into the slot under the cursor and becomes the tool's"
)
{
    BlockoutShape& shape = box({0.0f, 0.0f, -5.0f}, {2.0f, 2.0f, 2.0f});
    session.scene().updateTransforms();
    REQUIRE(session.editing()
                .dropMaterial({Vec3(0.0f, 1.0f, 5.0f), Vec3(0.0f, 0.0f, -1.0f)}, {builtin::kBlockoutRedMaterial}));
    CHECK(shape.owner()->getComponent<MeshRenderer>()->material(0).id == builtin::kBlockoutRedMaterial);
    CHECK(session.blockoutMaterial() == builtin::kBlockoutRedMaterial);
}
