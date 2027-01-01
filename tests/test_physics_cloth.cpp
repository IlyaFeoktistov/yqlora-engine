#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/Cloth.hpp>
#include <yqlora/physics/ClothMesh.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RuntimeMeshes.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cstdint>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFramesPerSecond = 60.0f;
// Клеток на сторону ткани в тестах: 13 x 13 частиц.
constexpr std::uint32_t kCells = 12;
constexpr int kRow = static_cast<int>(kCells) + 1;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    Node3D& floor(float top = 0.0f)
    {
        auto& node = scene.root()->addChild<Node3D>("Floor");
        node.transform().setPosition({0.0f, top - 0.5f, 0.0f});
        node.addComponent<BoxCollider>().setSize({40.0f, 1.0f, 40.0f});

        return node;
    }

    // Квадратная ткань side x side м из сетки kCells клеток. Лёжа - в
    // плоскости XZ; стоя - в плоскости XY, верхний ряд (вершины 0..kRow-1)
    // вверху.
    Cloth& cloth(Vec3 position, float side, bool standing)
    {
        auto& node = scene.root()->addChild<Node3D>("Cloth");
        node.transform().setPosition(position);
        node.transform().setScale(Vec3(side));
        if (standing) {
            node.transform().setRotation(glm::angleAxis(glm::radians(90.0f), Vec3(1.0f, 0.0f, 0.0f)));
        }
        auto& renderer = node.addComponent<MeshRenderer>();
        renderer.setMesh(addRuntimeMesh(services, makePlaneGrid(kCells)));

        return node.addComponent<Cloth>();
    }

    void run(float seconds, float framesPerSecond = kFramesPerSecond)
    {
        for (int i = 0; i < static_cast<int>(seconds * framesPerSecond); ++i) {
            scene.advance(1.0f / framesPerSecond);
        }
    }

    std::size_t softBodies()
    {
        return PhysicsWorldAccess::softBodyCount(*scene.system<PhysicsWorld>());
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

Node3D& nodeOf(Component& component)
{
    return static_cast<Node3D&>(*component.owner());
}

float lowest(const Cloth& cloth)
{
    float low = 1e9f;
    for (int i = 0; i < cloth.vertexCount(); ++i) {
        low = std::min(low, cloth.vertexPosition(i).y);
    }

    return low;
}

// Наибольшее растяжение ребра сетки относительно длины в покое.
float worstStretch(const Cloth& cloth, float cell)
{
    float worst = 0.0f;
    for (int v = 0; v < kRow; ++v) {
        for (int u = 0; u + 1 < kRow; ++u) {
            const float across = glm::length(
                cloth.vertexPosition(v * kRow + u + 1) - cloth.vertexPosition(v * kRow + u)
            );
            const float down = glm::length(
                cloth.vertexPosition(u * kRow + v + kRow) - cloth.vertexPosition(u * kRow + v)
            );
            worst = std::max({worst, across / cell - 1.0f, down / cell - 1.0f});
        }
    }

    return worst;
}

float speedOf(const Cloth& cloth, const std::vector<Vec3>& before, float seconds)
{
    float fastest = 0.0f;
    for (int i = 0; i < cloth.vertexCount(); ++i) {
        fastest = std::max(
            fastest,
            glm::length(cloth.vertexPosition(i) - before[static_cast<std::size_t>(i)]) / seconds
        );
    }

    return fastest;
}

std::vector<Vec3> positions(const Cloth& cloth)
{
    std::vector<Vec3> all;
    for (int i = 0; i < cloth.vertexCount(); ++i) {
        all.push_back(cloth.vertexPosition(i));
    }

    return all;
}

} // namespace

TEST_CASE("Cloth mesh: vertices on one place are one particle, triangles go over particles")
{
    MeshData mesh = makePlaneGrid(2);
    const std::size_t plain = mesh.vertices.size();
    // Шов развёртки: копия вершины 4 (середина) с другой развёрткой.
    Vertex seam = mesh.vertices[4];
    seam.uv0 = Vec2(0.9f);
    mesh.vertices.push_back(seam);
    *std::ranges::find(mesh.indices, 4u) = static_cast<std::uint32_t>(plain);

    const ClothMesh cloth = weldClothMesh(mesh);
    CHECK(cloth.positions.size() == plain);
    CHECK(cloth.particleOf.back() == cloth.particleOf[4]);
    CHECK(cloth.triangles.size() == mesh.indices.size() / MeshData::kTriangleCorners);

    SUBCASE("masses share the area: the whole cloth weighs its area times the mass per square metre")
    {
        const std::vector<float> masses = clothParticleMasses(cloth, cloth.positions, 0.5f);
        float total = 0.0f;
        for (const float mass : masses) {
            total += mass;
        }
        CHECK(total == doctest::Approx(0.5f));
    }
    SUBCASE("posing moves the seam copy with its particle and turns the normals")
    {
        std::vector<Vec3> standing = cloth.positions;
        for (Vec3& point : standing) {
            point = Vec3(point.x, -point.z, 0.0f);
        }
        MeshData drawn = mesh;
        poseClothVertices(cloth, standing, drawn);
        CHECK(drawn.vertices.back().position == drawn.vertices[4].position);
        CHECK(glm::abs(drawn.vertices[4].normal.z) == doctest::Approx(1.0f));
        CHECK(glm::abs(glm::dot(Vec3(drawn.vertices[4].tangent), drawn.vertices[4].normal)) < 1e-4f);
        CHECK(drawn.bounds.max.y == doctest::Approx(0.5f));
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth: a square cloth pinned by two corners sags and settles with the corners in place")
{
    // Лежит на высоте 3 м и закреплена за углы края z = -1.
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, false);
    flag.setDamping(2.0f);
    flag.pin(0, {});
    flag.pin(kRow - 1, {});
    run(0.05f);
    REQUIRE(flag.vertexCount() == kRow * kRow);
    const Vec3 left = flag.vertexPosition(0);
    const Vec3 right = flag.vertexPosition(kRow - 1);
    CHECK(glm::length(left - Vec3(-1.0f, 3.0f, -1.0f)) < 1e-3f);

    run(6.0f);
    CHECK(glm::length(flag.vertexPosition(0) - left) < 1e-3f);
    CHECK(glm::length(flag.vertexPosition(kRow - 1) - right) < 1e-3f);
    // Свободный край опустился на длину ткани, а она почти не растянулась.
    CHECK(lowest(flag) < 1.2f);
    CHECK(lowest(flag) > 0.8f);
    CHECK(worstStretch(flag, 2.0f / kCells) < 0.1f);

    const std::vector<Vec3> before = positions(flag);
    run(0.5f);
    CHECK(speedOf(flag, before, 0.5f) < 0.05f);
}

TEST_CASE_FIXTURE(Fixture, "Cloth: a free cloth falls on a box and lies on it, not through")
{
    floor();
    auto& box = scene.root()->addChild<Node3D>("Box");
    box.transform().setPosition({0.0f, 0.5f, 0.0f});
    box.addComponent<BoxCollider>().setSize(Vec3(1.0f));
    Cloth& sheet = cloth({0.0f, 2.0f, 0.0f}, 2.0f, false);
    sheet.setThickness(0.01f);

    run(4.0f);
    // Середина лежит на крышке ящика (изгиб держит её чуть выше), края
    // свисают ниже неё, но не под пол.
    const Vec3 middle = sheet.vertexPosition(kRow * kRow / 2);
    CHECK(middle.y >= 1.0f);
    CHECK(middle.y < 1.1f);
    CHECK(lowest(sheet) < 0.8f);
    CHECK(lowest(sheet) > -0.01f);

    SUBCASE("a cloth that does not collide with the layer of the box falls through it")
    {
        Cloth& ghost = cloth({0.0f, 2.0f, 0.0f}, 0.5f, false);
        ghost.setCollisionLayers(kAllLayers & ~maskOf(box.layer()));
        run(2.0f);
        CHECK(lowest(ghost) < -1.0f);
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth: a vertex with a pin weight between 0 and 1 stays within its distance of its place")
{
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, false);
    flag.setPinDistance(0.4f);
    // Тяжёлая ткань под вершиной тянет её дальше на то, что решатель не
    // успел поправить: чем больше итераций, тем точнее.
    flag.setIterations(32);
    flag.pin(0, {});
    flag.pin(kRow - 1, {});
    // Середина свободного края: сама по себе она упала бы на 2 м.
    const int loose = (kRow - 1) * kRow + kRow / 2;
    flag.setPinWeight(loose, 0.5f);
    const Vec3 place(0.0f, 3.0f, 1.0f);

    float farthest = 0.0f;
    for (int frame = 0; frame < 180; ++frame) {
        run(1.0f / kFramesPerSecond);
        farthest = std::max(farthest, glm::length(flag.vertexPosition(loose) - place));
    }
    CHECK(farthest <= 0.5f * 0.4f * 1.05f);
    CHECK(farthest > 0.1f);
}

TEST_CASE_FIXTURE(Fixture, "Cloth: moving the anchor node moves the pinned vertices in the same step")
{
    auto& pole = scene.root()->addChild<Node3D>("Pole");
    pole.transform().setPosition({0.0f, 4.0f, 0.0f});
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    flag.pin(0, NodeRef{pole.id()});
    flag.pin(kRow - 1, {});
    run(1.0f);
    const Vec3 pinned = flag.vertexPosition(0);
    const Vec3 own = flag.vertexPosition(kRow - 1);

    // Частота кадров не важна: закреплённая вершина приходит за один шаг.
    for (const float rate : {20.0f, 60.0f, 240.0f}) {
        CAPTURE(rate);
        const Vec3 start = flag.vertexPosition(0);
        pole.transform().setPosition(pole.transform().position() + Vec3(0.0f, 0.0f, 0.3f));
        // На 240 к/с не в каждом кадре есть шаг физики: до первого шага.
        for (int frame = 0; frame < 8 && flag.vertexPosition(0) == start; ++frame) {
            scene.advance(1.0f / rate);
        }
        CHECK(glm::length(flag.vertexPosition(0) - (start + Vec3(0.0f, 0.0f, 0.3f))) < 1e-3f);
    }
    CHECK(glm::length(flag.vertexPosition(kRow - 1) - own) < 1e-3f);
    CHECK(flag.vertexPosition(0).z == doctest::Approx(pinned.z + 0.9f).epsilon(0.001));
}

TEST_CASE_FIXTURE(Fixture, "Cloth: teleport carries the whole cloth with its node without stretching it")
{
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    flag.pin(0, {});
    flag.pin(kRow - 1, {});
    run(3.0f);
    const std::vector<Vec3> before = positions(flag);
    const float stretch = worstStretch(flag, 2.0f / kCells);

    const Vec3 jump(100.0f, 0.0f, -50.0f);
    nodeOf(flag).transform().setPosition(nodeOf(flag).transform().position() + jump);
    flag.teleport();
    for (int i = 0; i < flag.vertexCount(); ++i) {
        CHECK(glm::length(flag.vertexPosition(i) - (before[static_cast<std::size_t>(i)] + jump)) < 1e-3f);
    }
    run(1.0f / kFramesPerSecond);
    CHECK(worstStretch(flag, 2.0f / kCells) < stretch + 0.02f);
    CHECK(glm::length(flag.vertexPosition(kRow) - (before[kRow] + jump)) < 0.05f);

    SUBCASE("without teleport the free vertices are dragged across the world")
    {
        nodeOf(flag).transform().setPosition(nodeOf(flag).transform().position() + jump);
        run(1.0f / kFramesPerSecond);
        CHECK(worstStretch(flag, 2.0f / kCells) > 1.0f);
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth: the render mesh follows the particles in the node axes")
{
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    flag.pin(0, {});
    flag.pin(kRow - 1, {});
    run(1.0f);
    const auto& renderer = *nodeOf(flag).getComponent<MeshRenderer>();
    REQUIRE(renderer.runtimeMesh().id != 0);
    const LoadedData<MeshData> drawn = services.resources().get<MeshData>(renderer.runtimeMesh().id);
    REQUIRE(drawn);
    const std::size_t middle = kRow * kRow / 2;
    const Vec3 world(nodeOf(flag).worldMatrix() * Vec4(drawn.data->vertices[middle].position, 1.0f));
    // Меш - между двумя последними шагами, частица - на последнем.
    CHECK(glm::length(world - flag.vertexPosition(static_cast<int>(middle))) < 0.05f);

    SUBCASE("a cloth leaving the scene gives the renderer its own mesh back")
    {
        nodeOf(flag).removeComponent(flag);
        CHECK(renderer.drawnMesh() == renderer.mesh());
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth: a scene that does not play builds no soft bodies")
{
    scene.setPlaying(false);
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    run(0.5f);
    CHECK(softBodies() == 0);
    CHECK(flag.vertexCount() == 0);
    CHECK(nodeOf(flag).getComponent<MeshRenderer>()->runtimeMesh().id == 0);

    scene.setPlaying(true);
    run(0.1f);
    CHECK(softBodies() == 1);
}
