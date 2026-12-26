#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/NavigationBake.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/navigation/NavigationMeshData.hpp>
#include <yqlora/navigation/NavigationRegion3D.hpp>
#include <yqlora/navigation/NavigationWorld.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Длина пути по его углам.
float lengthOf(const std::vector<Vec3>& path)
{
    float length = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i) {
        length += glm::length(path[i] - path[i - 1]);
    }

    return length;
}

struct Fixture {
    Fixture()
    {
        scene.createRoot<Node3D>("Root");
        region = &scene.root()->addChild<NavigationRegion3D>("Region");
    }

    // Неподвижный ящик size, стоящий низом на bottom, в области.
    Node3D& box(const std::string& name, const Vec3& size, const Vec3& bottom)
    {
        auto& node = region->addChild<Node3D>(name);
        node.transform().setPosition(bottom + Vec3(0.0f, size.y * 0.5f, 0.0f));
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    // Пол 20x20 м с верхом на y = 0.
    void floor()
    {
        box("Floor", {20.0f, 0.2f, 20.0f}, {0.0f, -0.2f, 0.0f});
    }

    // Печёт карту области и отдаёт её области ресурсом.
    NavigationMeshData bake()
    {
        scene.advance(kFrame);
        std::string error;
        auto data = bakeNavigation(scene, *region, error);
        INFO(error);
        REQUIRE(data);
        region->map = {services.resources().addRuntime(*data)};

        return *data;
    }

    NavigationWorld& navigation()
    {
        return *scene.system<NavigationWorld>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    NavigationRegion3D* region = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Navigation: on a plane with a box a path goes around the box")
{
    floor();
    box("Wall", {1.0f, 1.0f, 6.0f}, Vec3(0.0f));
    bake();

    const Vec3 from(-4.0f, 0.0f, 0.0f);
    const Vec3 to(4.0f, 0.0f, 0.0f);
    const std::vector<Vec3> path = navigation().findPath(from, to);
    REQUIRE(path.size() >= 3);
    CHECK(glm::length(path.front() - from) < 0.3f);
    CHECK(glm::length(path.back() - to) < 0.3f);
    // Прямо через стену - 8 м; вокруг её конца - заметно длиннее.
    CHECK(lengthOf(path) > 9.0f);
    // Ни один угол не внутри стены с отступом на радиус агента.
    for (const Vec3& corner : path) {
        const bool insideWall = std::abs(corner.x) < 0.5f + region->agentRadius - 0.05f
                                && std::abs(corner.z) < 3.0f + region->agentRadius - 0.05f;
        CHECK_FALSE(insideWall);
    }
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a point off the map gives the nearest point of the map")
{
    floor();
    bake();

    // Над полом на метр: ближайшая точка - на полу под ней (высота карты
    // точна до клетки по высоте).
    const auto above = navigation().nearestPoint({2.0f, 1.0f, 3.0f});
    REQUIRE(above);
    CHECK(std::abs(above->y) <= region->cellHeight + 0.01f);
    CHECK(above->x == doctest::Approx(2.0f).epsilon(0.05));
    // За краем пола: точка у края карты (край отступает на радиус агента).
    const auto beyond = navigation().nearestPoint({10.5f, 0.0f, 0.0f});
    REQUIRE(beyond);
    CHECK(beyond->x < 10.0f - region->agentRadius + 0.2f);
    CHECK(beyond->x > 9.0f);
    // Далеко от карты - ничего.
    CHECK_FALSE(navigation().nearestPoint({50.0f, 0.0f, 0.0f}));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a ray along the map stops at the box, a free one goes through")
{
    floor();
    box("Wall", {1.0f, 1.0f, 6.0f}, Vec3(0.0f));
    bake();

    const auto blocked = navigation().raycast({-4.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f});
    REQUIRE(blocked);
    CHECK(blocked->x == doctest::Approx(-0.5f - region->agentRadius).epsilon(0.1));
    CHECK_FALSE(navigation().raycast({-4.0f, 0.0f, 5.0f}, {4.0f, 0.0f, 5.0f}));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: a step lower than the step height is walked, a higher one splits the map")
{
    floor();
    box("Low Step", {4.0f, 0.2f, 4.0f}, {-5.0f, 0.0f, 0.0f});
    box("High Ledge", {4.0f, 1.0f, 4.0f}, {5.0f, 0.0f, 0.0f});
    bake();

    // На ступеньку 0.2 м агент поднимается.
    CHECK_FALSE(navigation().findPath({-1.0f, 0.0f, 0.0f}, {-5.0f, 0.2f, 0.0f}).empty());
    // На уступ в метр - нет: он отдельная карта без пути с пола.
    CHECK(navigation().findPath({1.0f, 0.0f, 0.0f}, {5.0f, 1.0f, 0.0f}).empty());
}

TEST_CASE_FIXTURE(Fixture, "Navigation: without a baked map no path is found")
{
    floor();
    scene.advance(kFrame);
    CHECK(navigation().findPath({-4.0f, 0.0f, 0.0f}, {4.0f, 0.0f, 0.0f}).empty());
    CHECK_FALSE(navigation().nearestPoint(Vec3(0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Navigation: the map file goes through writing and loading unchanged")
{
    floor();
    const NavigationMeshData data = bake();
    REQUIRE_FALSE(data.tiles.empty());

    const std::vector<std::uint8_t> bytes = navigationMeshFileBytes(data);
    std::string error;
    const auto loaded = navigationMeshFromBytes({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, error);
    REQUIRE(loaded);
    CHECK(*loaded == data);
    // Обрезанный файл - ошибка, а не порча памяти.
    CHECK_FALSE(navigationMeshFromBytes({reinterpret_cast<const char*>(bytes.data()), bytes.size() / 2}, error));
    CHECK_FALSE(navigationMeshFromBytes("not a map", error));
}
