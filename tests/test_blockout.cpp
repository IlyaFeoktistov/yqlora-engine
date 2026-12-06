#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/blockout/BlockoutMeshes.hpp>
#include <yqlora/blockout/BlockoutShape.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/CharacterController.hpp>
#include <yqlora/physics/MeshCollider.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/RigidBody.hpp>
#include <yqlora/physics/SphereCollider.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <utility>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr int kFramesPerSecond = 60;
constexpr float kGravity = -9.81f;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    BlockoutShape& shape(const std::string& name, BlockoutKind kind, const Vec3& position = Vec3(0.0f))
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        node.addComponent<MeshRenderer>();
        auto& blockout = node.addComponent<BlockoutShape>();
        blockout.setKind(kind);
        node.addComponent<MeshCollider>().setSource(MeshSource::Renderer);

        return blockout;
    }

    const MeshData* drawn(const BlockoutShape& blockout)
    {
        const auto* renderer = blockout.owner()->getComponent<MeshRenderer>();

        return services.resources().find<MeshData>(renderer->drawnMesh().id);
    }

    void run(float seconds)
    {
        for (int i = 0; i < static_cast<int>(seconds * kFramesPerSecond); ++i) {
            scene.advance(kFrame);
        }
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

// Положение с точностью до десятой миллиметра: вершины разных граней в
// одной точке - одна вершина.
using Key = std::tuple<long, long, long>;

Key keyOf(const Vec3& point)
{
    constexpr float kWeld = 1e4f;

    return {std::lround(point.x * kWeld), std::lround(point.y * kWeld), std::lround(point.z * kWeld)};
}

struct MeshCheck {
    bool closed = true;
    float volume = 0.0f;
    bool normalsMatch = true;
    bool uvInMetres = true;
};

// Замкнут: каждое ребро (по положениям) у ровно двух треугольников, и
// встречаются они в разных направлениях. Объём со знаком: больше нуля - нормали
// наружу. UV в метрах: длина ребра в UV равна его длине в пространстве.
MeshCheck check(const MeshData& mesh)
{
    MeshCheck result;
    std::map<std::pair<Key, Key>, int> directed;
    for (std::size_t i = 0; i < mesh.indices.size(); i += MeshData::kTriangleCorners) {
        const Vertex* corner[3];
        for (int k = 0; k < 3; ++k) {
            corner[k] = &mesh.vertices[mesh.indices[i + k]];
        }
        const Vec3 a = corner[0]->position;
        const Vec3 b = corner[1]->position;
        const Vec3 c = corner[2]->position;
        result.volume += glm::dot(a, glm::cross(b, c)) / 6.0f;
        const Vec3 normal = glm::cross(b - a, c - a);
        if (glm::length(normal) > 1e-6f && glm::dot(glm::normalize(normal), corner[0]->normal) < 0.99f) {
            result.normalsMatch = false;
        }
        for (int k = 0; k < 3; ++k) {
            const Vertex& from = *corner[k];
            const Vertex& to = *corner[(k + 1) % 3];
            ++directed[{keyOf(from.position), keyOf(to.position)}];
            const float space = glm::length(to.position - from.position);
            const float uv = glm::length(to.uv0 - from.uv0);
            if (std::abs(space - uv) > 1e-3f) {
                result.uvInMetres = false;
            }
        }
    }
    for (const auto& [edge, count] : directed) {
        const auto back = directed.find({edge.second, edge.first});
        if (count != 1 || back == directed.end() || back->second != 1) {
            result.closed = false;
        }
    }

    return result;
}

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "BlockoutShape: every kind is a closed mesh with outward normals, UVs in metres and its size"
)
{
    const Vec3 size(2.0f, 1.5f, 3.0f);
    struct Expected {
        BlockoutKind kind;
        float volume;
    };
    const float stairsVolume = [&] {
        constexpr int kSteps = 8;
        float sum = 0.0f;
        for (int i = 1; i <= kSteps; ++i) {
            sum += size.x * (size.z / kSteps) * (size.y * static_cast<float>(i) / kSteps);
        }

        return sum;
    }();
    const Expected kinds[] = {
        {BlockoutKind::Box, size.x * size.y * size.z},
        {BlockoutKind::Ramp, size.x * size.y * size.z * 0.5f},
        {BlockoutKind::Wedge, size.x * size.y * size.z * 0.5f},
        {BlockoutKind::Stairs, stairsVolume},
        // Стена минус проём 1 x 2 м по умолчанию (выше стены - до её верха).
        {BlockoutKind::Doorway, size.x * size.y * size.z - 1.0f * (size.y - kMinBlockoutSize) * size.z},
        {BlockoutKind::Arch, 0.0f},
    };
    for (const Expected& expected : kinds) {
        CAPTURE(static_cast<int>(expected.kind));
        BlockoutShape& blockout = shape("Shape", expected.kind);
        blockout.setSize(size);
        const MeshData* mesh = drawn(blockout);
        REQUIRE(mesh);
        const MeshCheck result = check(*mesh);
        CHECK(result.closed);
        CHECK(result.normalsMatch);
        CHECK(result.uvInMetres);
        CHECK(result.volume > 0.0f);
        if (expected.volume > 0.0f) {
            CHECK(result.volume == doctest::Approx(expected.volume).epsilon(0.01));
        }
        CHECK(mesh->bounds.min.y == doctest::Approx(0.0f));
        CHECK(mesh->bounds.max.y == doctest::Approx(size.y));
        CHECK(mesh->bounds.max.x - mesh->bounds.min.x == doctest::Approx(size.x));
        CHECK(mesh->bounds.max.z - mesh->bounds.min.z == doctest::Approx(size.z));
        scene.destroy(*blockout.owner());
        scene.advance(kFrame);
    }

    BlockoutShape& column = shape("Column", BlockoutKind::Cylinder);
    column.setRadius(0.5f);
    column.setHeight(2.0f);
    column.setSegments(32);
    const MeshCheck round = check(*drawn(column));
    CHECK(round.closed);
    CHECK(round.uvInMetres);
    // Площадь 32-угольника близка к кругу.
    CHECK(round.volume == doctest::Approx(glm::pi<float>() * 0.25f * 2.0f).epsilon(0.01));

    column.setPivot(BlockoutPivot::Center);
    CHECK(drawn(column)->bounds.min.y == doctest::Approx(-1.0f));
    CHECK(drawn(column)->bounds.max.y == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "BlockoutShape: a closed wall of four points has no gaps at the corners")
{
    BlockoutShape& room = shape("Room", BlockoutKind::Wall);
    room.setPoints({{-2.0f, -3.0f}, {2.0f, -3.0f}, {2.0f, 3.0f}, {-2.0f, 3.0f}});
    room.setClosed(true);
    room.setHeight(3.0f);
    room.setThickness(0.2f);
    const MeshCheck result = check(*drawn(room));
    CHECK(result.closed);
    CHECK(result.normalsMatch);
    CHECK(result.uvInMetres);
    // Срезанные углы: объём - периметр по средней линии на толщину и высоту.
    CHECK(result.volume == doctest::Approx(2.0f * (4.0f + 6.0f) * 0.2f * 3.0f).epsilon(0.01));

    // Открытая ломаная - тоже замкнутое тело, с торцами.
    room.setClosed(false);
    CHECK(check(*drawn(room)).closed);
}

TEST_CASE_FIXTURE(Fixture, "BlockoutShape: a change rebuilds the mesh in the same frame, the collider in the next step")
{
    BlockoutShape& floor = shape("Floor", BlockoutKind::Box);
    floor.setSize({10.0f, 1.0f, 10.0f});
    const ResourceRef mesh = floor.mesh();
    CHECK(drawn(floor)->bounds.max.x == doctest::Approx(5.0f));
    floor.setSize({20.0f, 2.0f, 20.0f});
    // Тот же меш из кода с новыми данными.
    CHECK(floor.mesh() == mesh);
    CHECK(drawn(floor)->bounds.max.x == doctest::Approx(10.0f));
    CHECK(floor.boundsMax().y == doctest::Approx(2.0f));

    scene.advance(kFrame);
    const auto hit = scene.system<PhysicsWorld>()->raycast({8.0f, 10.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, 20.0f);
    REQUIRE(hit);
    CHECK(hit->point.y == doctest::Approx(2.0f).epsilon(0.01));

    // Ушла из сцены - меш из кода удалён.
    scene.destroy(*floor.owner());
    scene.advance(kFrame);
    CHECK(services.resources().find<MeshData>(mesh.id) == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "BlockoutShape: a ball rolls down a ramp")
{
    BlockoutShape& ground = shape("Ground", BlockoutKind::Box, {0.0f, -1.0f, 0.0f});
    ground.setSize({40.0f, 1.0f, 40.0f});
    BlockoutShape& slope = shape("Ramp", BlockoutKind::Ramp);
    slope.setSize({4.0f, 2.0f, 6.0f});
    auto& ball = scene.root()->addChild<Node3D>("Ball");
    // Над высокой частью рампы, у её заднего края.
    ball.transform().setPosition({0.0f, 2.5f, 2.0f});
    ball.addComponent<RigidBody>().setInterpolation(false);
    ball.addComponent<SphereCollider>().setRadius(0.25f);
    run(3.0f);
    // Скатился вперёд, к низу рампы (вдоль -Z).
    CHECK(ball.worldPosition().z < -3.0f);
}

TEST_CASE_FIXTURE(Fixture, "BlockoutShape: a character walks up stairs whose steps are below its stepHeight")
{
    BlockoutShape& ground = shape("Ground", BlockoutKind::Box, {0.0f, -1.0f, 0.0f});
    ground.setSize({40.0f, 1.0f, 40.0f});
    BlockoutShape& flight = shape("Stairs", BlockoutKind::Stairs, {0.0f, 0.0f, 4.0f});
    flight.setSize({2.0f, 1.6f, 4.0f});
    flight.setSteps(8);
    auto& walkerNode = scene.root()->addChild<Node3D>("Walker");
    walkerNode.transform().setPosition({0.0f, 0.0f, 0.0f});
    auto& controller = walkerNode.addComponent<CharacterController>();
    CHECK(flight.stepHeight() < controller.stepHeight());
    float fall = 0.0f;
    float highest = 0.0f;
    for (int i = 0; i < 4 * kFramesPerSecond; ++i) {
        scene.advance(kFrame);
        fall = controller.isGrounded() ? 0.0f : fall + kGravity * kFrame;
        controller.move({0.0f, fall, 2.0f}, kFrame);
        highest = std::max(highest, walkerNode.worldPosition().y);
    }
    // Поднялся на верх пролёта (а дальше сошёл с него обратно на пол).
    CHECK(highest == doctest::Approx(flight.size().y).epsilon(0.02));
}

TEST_CASE_FIXTURE(Fixture, "BlockoutShape: a saved and loaded scene gives the same mesh")
{
    BlockoutShape& doorway = shape("Doorway", BlockoutKind::Doorway);
    doorway.setSize({4.0f, 3.0f, 0.3f});
    doorway.setOpeningSize({1.2f, 1.0f});
    doorway.setOpeningOffset({0.5f, 1.0f});
    const MeshData before = *drawn(doorway);
    const SceneSerializer serializer{registry};
    const std::string json = serializer.toJson(scene);

    Scene copy{services};
    copy.setPlaying(true);
    REQUIRE(serializer.fromJson(copy, json));
    const auto* loaded = copy.root()->children().front()->getComponent<BlockoutShape>();
    REQUIRE(loaded);
    CHECK(loaded->kind() == BlockoutKind::Doorway);
    CHECK(loaded->openingOffset() == Vec2(0.5f, 1.0f));
    const auto* renderer = loaded->owner()->getComponent<MeshRenderer>();
    const MeshData* after = services.resources().find<MeshData>(renderer->drawnMesh().id);
    REQUIRE(after);
    CHECK(renderer->drawnMesh() != doorway.mesh());
    REQUIRE(after->vertices.size() == before.vertices.size());
    CHECK(after->indices == before.indices);
    for (std::size_t i = 0; i < before.vertices.size(); ++i) {
        CHECK(after->vertices[i].position == before.vertices[i].position);
    }
    // Окно: дыра со всех сторон - тело всё равно замкнуто.
    CHECK(check(*after).closed);
}
