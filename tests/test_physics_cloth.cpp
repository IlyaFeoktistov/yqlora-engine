#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/Cloth.hpp>
#include <yqlora/physics/ClothBindingCache.hpp>
#include <yqlora/physics/ClothLevels.hpp>
#include <yqlora/physics/ClothMesh.hpp>
#include <yqlora/physics/PhysicsRuntime.hpp>
#include <yqlora/physics/PhysicsSettings.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>
#include <yqlora/physics/PhysicsWorldAccess.hpp>
#include <yqlora/physics/Rope.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/Camera3D.hpp>
#include <yqlora/render/MeshData.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/render/RuntimeMeshes.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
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

namespace {

// Ровный ветер speed вдоль -Z без порывов и турбулентности.
WindZone& steadyWind(Scene& scene, float speed)
{
    auto& node = scene.root()->addChild<Node3D>("Wind");
    auto& zone = node.addComponent<WindZone>();
    zone.speed = speed;
    zone.turbulence = 0.0f;
    zone.gustStrength = 0.0f;

    return zone;
}

// Угол от вертикали вниз до направления от середины верхнего края к
// середине нижнего, градусы: 0 - висит, 90 - лежит по горизонтали.
float liftDegrees(const Cloth& cloth)
{
    const Vec3 top = cloth.vertexPosition(kRow / 2);
    const Vec3 bottom = cloth.vertexPosition((kRow - 1) * kRow + kRow / 2);
    const Vec3 along = glm::normalize(bottom - top);

    return glm::degrees(std::acos(std::clamp(-along.y, -1.0f, 1.0f)));
}

} // namespace

TEST_CASE_FIXTURE(
    Fixture,
    "Cloth: a cloth pinned by one edge rises near horizontal in a 10 m/s wind and hangs without it"
)
{
    Cloth& flag = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    for (int u = 0; u < kRow; ++u) {
        flag.pin(u, {});
    }
    run(3.0f);
    CHECK(liftDegrees(flag) < 5.0f);

    steadyWind(scene, 10.0f);
    // Порывы по времени: угол проверяется за окно, а не в одно мгновение.
    run(3.0f);
    float lowest = 90.0f;
    for (int frame = 0; frame < 120; ++frame) {
        run(1.0f / kFramesPerSecond);
        lowest = std::min(lowest, liftDegrees(flag));
    }
    CHECK(lowest > 65.0f);
    // Ветер дует вдоль -Z: туда ткань и поднялась.
    CHECK(flag.vertexPosition((kRow - 1) * kRow + kRow / 2).z < -1.0f);
}

TEST_CASE_FIXTURE(Fixture, "Cloth: air drag without wind slows a falling cloth")
{
    Cloth& sheet = cloth({0.0f, 50.0f, 0.0f}, 2.0f, false);
    Cloth& bare = cloth({10.0f, 50.0f, 0.0f}, 2.0f, false);
    bare.setDragCoefficient(0.0f);
    bare.setLiftCoefficient(0.0f);
    run(1.5f);
    const float slowed = 50.0f - sheet.vertexPosition(kRow * kRow / 2).y;
    const float free = 50.0f - bare.vertexPosition(kRow * kRow / 2).y;
    // Без воздуха - почти g t^2 / 2, с ним - около скорости, при которой
    // сопротивление держит вес ткани (около 2 м/с).
    CHECK(free > 10.0f);
    CHECK(slowed < 0.5f * free);
    CHECK(slowed > 1.0f);
}

TEST_CASE("Cloth levels: a cloth on a distance border does not switch levels each frame")
{
    constexpr float kSimulate = 30.0f;
    constexpr float kReduced = 80.0f;
    CHECK(clothLevelAt(ClothLevel::Full, 10.0f, kSimulate, kReduced) == ClothLevel::Full);
    CHECK(clothLevelAt(ClothLevel::Full, 50.0f, kSimulate, kReduced) == ClothLevel::Reduced);
    CHECK(clothLevelAt(ClothLevel::Full, 100.0f, kSimulate, kReduced) == ClothLevel::Frozen);

    // Дрожь около границы в пределах запаса уровня не меняет.
    for (const float wobble : {-1.0f, 1.0f, -2.0f, 2.0f}) {
        CHECK(clothLevelAt(ClothLevel::Full, kSimulate + wobble, kSimulate, kReduced) == ClothLevel::Full);
        CHECK(clothLevelAt(ClothLevel::Reduced, kSimulate + wobble, kSimulate, kReduced) == ClothLevel::Reduced);
        CHECK(clothLevelAt(ClothLevel::Reduced, kReduced + wobble, kSimulate, kReduced) == ClothLevel::Reduced);
        CHECK(clothLevelAt(ClothLevel::Frozen, kReduced + wobble, kSimulate, kReduced) == ClothLevel::Frozen);
    }
    CHECK(clothLevelAt(ClothLevel::Full, kSimulate * 1.2f, kSimulate, kReduced) == ClothLevel::Reduced);
    CHECK(clothLevelAt(ClothLevel::Reduced, kSimulate * 0.8f, kSimulate, kReduced) == ClothLevel::Full);
}

TEST_CASE("Cloth levels: the budget freezes the farthest cloths first")
{
    const std::vector<ClothDemand> demands{{100, 40.0f}, {100, 5.0f}, {100, 20.0f}, {10, 60.0f}};
    CHECK(clothBudgetFreezes(demands, 250) == std::vector<bool>{true, false, false, true});
    CHECK(clothBudgetFreezes(demands, 1000) == std::vector<bool>{false, false, false, false});
}

TEST_CASE("Cloth levels: the view cone holds what a 21:9 screen shows and nothing behind the camera")
{
    const Vec3 eye(0.0f);
    const Vec3 forward(0.0f, 0.0f, -1.0f);
    CHECK(insideViewCone(eye, forward, 60.0f, {0.0f, 0.0f, -10.0f}, 0.5f));
    // Угол кадра 21:9: по горизонтали дальше половины вертикального угла.
    const float corner = std::tan(glm::radians(30.0f)) * 10.0f;
    CHECK(insideViewCone(eye, forward, 60.0f, {corner * 2.3f, corner * 0.9f, -10.0f}, 0.1f));
    CHECK_FALSE(insideViewCone(eye, forward, 60.0f, {0.0f, 0.0f, 10.0f}, 0.5f));
    CHECK(insideViewCone(eye, forward, 60.0f, {0.0f, 0.0f, 0.3f}, 0.5f));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Cloth: a cloth beyond reducedDistance stands still in its last pose and rides with its node"
)
{
    auto& camera = scene.root()->addChild<Camera3D>("Camera");
    camera.transform().setPosition({0.0f, 3.0f, 0.0f});
    Cloth& near = cloth({0.0f, 3.0f, -10.0f}, 2.0f, true);
    near.pin(0, {});
    Cloth& far = cloth({0.0f, 3.0f, -200.0f}, 2.0f, true);
    far.pin(0, {});
    run(0.5f);
    CHECK_FALSE(near.frozen());
    CHECK(near.activeIterations() == near.iterations());
    REQUIRE(far.frozen());
    const std::vector<Vec3> pose = positions(far);
    run(0.5f);
    CHECK(positions(far) == pose);

    const Vec3 shift(0.0f, 0.0f, 5.0f);
    nodeOf(far).transform().setPosition(nodeOf(far).transform().position() + shift);
    run(1.0f / kFramesPerSecond);
    for (int i = 0; i < far.vertexCount(); ++i) {
        CHECK(glm::length(far.vertexPosition(i) - (pose[static_cast<std::size_t>(i)] + shift)) < 1e-3f);
    }

    SUBCASE("coming near, it thaws where its node is now")
    {
        nodeOf(far).transform().setPosition({0.0f, 3.0f, -15.0f});
        run(1.0f / kFramesPerSecond);
        CHECK_FALSE(far.frozen());
        CHECK(glm::length(far.vertexPosition(0) - Vec3(-1.0f, 4.0f, -15.0f)) < 1e-3f);
    }
    SUBCASE("between the distances and behind the camera it runs with reduced iterations")
    {
        nodeOf(far).transform().setPosition({0.0f, 3.0f, -50.0f});
        run(1.0f / kFramesPerSecond);
        CHECK(far.activeIterations() == far.reducedIterations());
        nodeOf(near).transform().setPosition({0.0f, 3.0f, 10.0f});
        near.teleport();
        run(1.0f / kFramesPerSecond);
        CHECK(near.activeIterations() == near.reducedIterations());
    }
}

TEST_CASE_FIXTURE(Fixture, "Cloth: a cloth with more particles than maxVertices does not simulate")
{
    Cloth& big = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    big.setMaxVertices(kRow * kRow - 1);
    run(0.5f);
    CHECK(big.frozen());
    big.setMaxVertices(kRow * kRow);
    run(0.1f);
    CHECK_FALSE(big.frozen());
}

TEST_CASE("Cloth: over the project budget the farthest cloth freezes")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    const std::filesystem::path directory = test::freshDirectory("cloth_budget");
    REQUIRE(Project::create(directory, "Game", registry));
    std::optional<Project> project(*Project::open(directory, registry));
    project->settings().get<PhysicsSettings>().setClothBudget(kRow * kRow + 10);
    services.setProject(&*project);
    {
        Scene scene{services};
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        scene.root()->addChild<Camera3D>("Camera").transform().setPosition({0.0f, 3.0f, 0.0f});
        const auto add = [&](float z) -> Cloth& {
            auto& node = scene.root()->addChild<Node3D>("Cloth");
            node.transform().setPosition({0.0f, 3.0f, z});
            node.addComponent<MeshRenderer>().setMesh(addRuntimeMesh(services, makePlaneGrid(kCells)));

            return node.addComponent<Cloth>();
        };
        Cloth& farther = add(-20.0f);
        Cloth& nearer = add(-5.0f);
        for (int i = 0; i < 10; ++i) {
            scene.advance(1.0f / kFramesPerSecond);
        }
        CHECK_FALSE(nearer.frozen());
        CHECK(farther.frozen());
    }
    services.setProject(nullptr);
}

TEST_CASE("Cloth binding: a render vertex lying on a sim triangle follows it exactly")
{
    const MeshData render = makePlaneGrid(6);
    const ClothMesh sim = weldClothMesh(makePlaneGrid(2));
    const ClothBinding binding = bindClothMesh(sim, render);
    REQUIRE(binding.vertices.size() == render.vertices.size());

    // Частицы симуляции смяты как попало: вершина отрисовки на
    // треугольнике стоит в той же точке смятого треугольника.
    std::vector<Vec3> bent = sim.positions;
    for (std::size_t i = 0; i < bent.size(); ++i) {
        const auto wave = static_cast<float>(i);
        bent[i] += Vec3(0.1f * std::sin(wave), 0.3f * std::cos(wave * 1.7f), 0.05f * wave);
    }
    MeshData drawn = render;
    poseBoundVertices(sim, binding, bent, drawn);
    for (std::size_t i = 0; i < render.vertices.size(); ++i) {
        CAPTURE(i);
        const ClothBinding::Attach& attach = binding.vertices[i];
        const auto& triangle = sim.triangles[attach.triangle];
        const Vec3 expected = bent[triangle[0]] * attach.barycentric.x + bent[triangle[1]] * attach.barycentric.y
                              + bent[triangle[2]] * attach.barycentric.z;
        CHECK(glm::length(drawn.vertices[i].position - expected) < 1e-4f);
        CHECK(glm::length(drawn.vertices[i].normal) == doctest::Approx(1.0f));
    }

    SUBCASE("a vertex off the sim mesh keeps its offset from it")
    {
        MeshData raised = render;
        for (Vertex& vertex : raised.vertices) {
            vertex.position.y += 0.02f;
        }
        const ClothBinding above = bindClothMesh(sim, raised);
        MeshData posed = raised;
        poseBoundVertices(sim, above, sim.positions, posed);
        for (std::size_t i = 0; i < raised.vertices.size(); ++i) {
            CHECK(glm::length(posed.vertices[i].position - raised.vertices[i].position) < 1e-4f);
        }
    }
}

TEST_CASE_FIXTURE(
    Fixture,
    "Cloth: a detailed mesh over a coarse sim mesh simulates the coarse one and binds once per pair of revisions"
)
{
    const ResourceRef coarse = addRuntimeMesh(services, makePlaneGrid(4));
    ClothBindingCache& bindings = services.physics().clothBindings();
    const std::uint64_t before = bindings.computed();
    Cloth& first = cloth({0.0f, 3.0f, 0.0f}, 2.0f, true);
    first.setSimMesh(coarse);
    first.pin(0, {});
    first.pin(4, {});
    // Вторая ткань из тех же мешей: привязка у них общая.
    Cloth& second = cloth({5.0f, 3.0f, 0.0f}, 2.0f, true);
    nodeOf(second).getComponent<MeshRenderer>()->setMesh(nodeOf(first).getComponent<MeshRenderer>()->mesh());
    second.setSimMesh(coarse);
    run(0.5f);
    CHECK(first.vertexCount() == 25);
    CHECK(bindings.computed() == before + 1);

    // Перестройка по новым значениям привязку не считает заново.
    first.setPinDistance(0.2f);
    run(0.1f);
    CHECK(bindings.computed() == before + 1);

    // Новая ревизия меша симуляции - новая привязка.
    REQUIRE(updateRuntimeMesh(services, coarse, makePlaneGrid(4)));
    run(0.1f);
    CHECK(bindings.computed() == before + 2);

    const auto& renderer = *nodeOf(first).getComponent<MeshRenderer>();
    const LoadedData<MeshData> drawn = services.resources().get<MeshData>(renderer.runtimeMesh().id);
    REQUIRE(drawn);
    CHECK(drawn.data->vertices.size() == static_cast<std::size_t>(kRow * kRow));
}

namespace {

struct RopeFixture : Fixture {
    Rope& rope(Vec3 start, float length)
    {
        auto& node = scene.root()->addChild<Node3D>("Rope");
        node.transform().setPosition(start);
        node.addComponent<MeshRenderer>();

        Rope& result = node.addComponent<Rope>();
        result.setLength(length);

        return result;
    }

    float ropeLength(const Rope& line)
    {
        float total = 0.0f;
        for (int i = 1; i < line.vertexCount(); ++i) {
            total += glm::length(line.vertexPosition(i) - line.vertexPosition(i - 1));
        }

        return total;
    }
};

} // namespace

TEST_CASE_FIXTURE(RopeFixture, "Rope: a 2 m rope with its ends pinned 1.5 m apart sags and keeps its length")
{
    auto& post = scene.root()->addChild<Node3D>("Post");
    post.transform().setPosition({1.5f, 3.0f, 0.0f});
    Rope& line = rope({0.0f, 3.0f, 0.0f}, 2.0f);
    line.setDamping(1.0f);
    line.setPinEnd(true);
    line.setEndPosition({1.5f, 0.0f, 0.0f});
    line.setEndNode(NodeRef{post.id()});
    run(5.0f);
    REQUIRE(line.vertexCount() == line.segments() + 1);
    CHECK(glm::length(line.point(0.0f) - Vec3(0.0f, 3.0f, 0.0f)) < 1e-3f);
    CHECK(glm::length(line.point(1.0f) - Vec3(1.5f, 3.0f, 0.0f)) < 1e-3f);
    CHECK(ropeLength(line) == doctest::Approx(2.0f).epsilon(0.03));
    // Провисание верёвки 2 м между точками в 1.5 м - около 0.6 м.
    CHECK(line.point(0.5f).y < 3.0f - 0.4f);

    SUBCASE("a cut end falls")
    {
        line.setPinEnd(false);
        run(2.0f);
        CHECK(line.point(1.0f).y < 3.0f - 1.5f);
        CHECK(glm::length(line.point(0.0f) - Vec3(0.0f, 3.0f, 0.0f)) < 1e-3f);
    }
}

TEST_CASE_FIXTURE(RopeFixture, "Rope: a rope in a scene that does not play is drawn as a tube in its rest pose")
{
    scene.setPlaying(false);
    Rope& line = rope({0.0f, 3.0f, 0.0f}, 2.0f);
    line.setSides(6);
    line.setSegments(4);
    const auto& renderer = *nodeOf(line).getComponent<MeshRenderer>();
    REQUIRE(renderer.runtimeMesh().id != 0);
    const LoadedData<MeshData> tube = services.resources().get<MeshData>(renderer.runtimeMesh().id);
    REQUIRE(tube);
    // Кольца по 7 вершин (шов повторён) на 5 точках и две крышки.
    CHECK(tube.data->vertices.size() == 5 * 7 + 2 * (1 + 7));
    CHECK(tube.data->bounds.min.z == doctest::Approx(-2.0f - 0.0f).epsilon(0.01));
    CHECK(line.point(1.0f) == Vec3(0.0f, 3.0f, -2.0f));
    CHECK(softBodies() == 0);
}
