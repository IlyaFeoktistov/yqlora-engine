#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/camera/FollowCamera.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/ComponentSnapshot.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/MeshCreation.hpp>
#include <yqlora/editor/Picking.hpp>
#include <yqlora/editor/SceneEditing.hpp>
#include <yqlora/editor/Snapping.hpp>
#include <yqlora/editor/SplineEditing.hpp>
#include <yqlora/gameplay/PathMover.hpp>
#include <yqlora/import/ImportLoaders.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/platform/Files.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/render/MeshRenderer.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/resource/BuiltinResources.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/splines/Spline.hpp>
#include <yqlora/splines/SplineMesh.hpp>
#include <yqlora/splines/SplineScatter.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

// Допуск расстояний в метрах.
constexpr float kNear = 1e-3f;

// Сцена с узлом "Path" в position и сплайном на нём.
struct Fixture {
    explicit Fixture(const Vec3& position = Vec3(0.0f))
    {
        scene.createRoot<Node3D>("Root");
        node = &scene.root()->addChild<Node3D>("Path");
        node->transform().setPosition(position);
        spline = &node->addComponent<Spline>();
        scene.updateTransforms();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* node = nullptr;
    Spline* spline = nullptr;
};

// Изогнутая змейка из точек Auto.
std::vector<SplinePoint> snake()
{
    return {
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {4.0f, 0.0f, -3.0f}},
        {.position = {8.0f, 2.0f, 1.0f}},
        {.position = {12.0f, 0.0f, -2.0f}},
    };
}

} // namespace

TEST_CASE("Spline: the end of the length is the last point, equal steps of distance are equal steps along the curve")
{
    Fixture fixture({1.0f, 2.0f, 3.0f});
    fixture.spline->setPoints(snake());
    const float length = fixture.spline->length();
    // Изогнутая кривая длиннее прямой между концами.
    CHECK(length > glm::length(Vec3(12.0f, 0.0f, -2.0f)));
    CHECK(glm::length(fixture.spline->pointAt(0.0f) - Vec3(1.0f, 2.0f, 3.0f)) < kNear);
    CHECK(glm::length(fixture.spline->pointAt(length) - Vec3(13.0f, 2.0f, 1.0f)) < kNear);
    // Открытый держится концов.
    CHECK(glm::length(fixture.spline->pointAt(length + 5.0f) - Vec3(13.0f, 2.0f, 1.0f)) < kNear);
    CHECK(glm::length(fixture.spline->pointAt(-5.0f) - Vec3(1.0f, 2.0f, 3.0f)) < kNear);

    constexpr int kSteps = 200;
    const float step = length / static_cast<float>(kSteps);
    float shortest = std::numeric_limits<float>::max();
    float longest = 0.0f;
    for (int i = 0; i < kSteps; ++i) {
        const float chord = glm::length(
            fixture.spline->pointAt(static_cast<float>(i + 1) * step)
            - fixture.spline->pointAt(static_cast<float>(i) * step)
        );
        shortest = std::min(shortest, chord);
        longest = std::max(longest, chord);
    }
    CHECK(longest / shortest < 1.01f);
    CHECK(fixture.spline->distanceAtFraction(0.5f) == doctest::Approx(length * 0.5f));
}

TEST_CASE("Spline: the nearest distance of a point on the curve is its distance, of a point beside it - the foot")
{
    Fixture fixture;
    fixture.spline->setPoints(snake());
    const float length = fixture.spline->length();
    for (const float share : {0.0f, 0.13f, 0.37f, 0.5f, 0.81f, 1.0f}) {
        CAPTURE(share);
        const float distance = length * share;
        CHECK(
            fixture.spline->nearestDistance(fixture.spline->pointAt(distance))
            == doctest::Approx(distance).epsilon(1e-4)
        );
    }
    // Точка в метре сбоку от кривой: ближайшее место - основание перпендикуляра.
    const float distance = length * 0.4f;
    const Vec3 tangent = fixture.spline->tangentAt(distance);
    const Vec3 side = glm::normalize(glm::cross(tangent, Vec3(0.0f, 1.0f, 0.0f)));
    const Vec3 beside = fixture.spline->pointAt(distance) + side;
    CHECK(fixture.spline->nearestDistance(beside) == doctest::Approx(distance).epsilon(1e-3));
}

TEST_CASE("Spline: a closed spline goes on smoothly through its first point, with no jump of the frame")
{
    Fixture fixture;
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {6.0f, 1.0f, 0.0f}},
        {.position = {6.0f, 3.0f, -6.0f}},
        {.position = {0.0f, 1.0f, -6.0f}},
    });
    fixture.spline->setClosed(true);
    const float length = fixture.spline->length();
    constexpr float kEpsilon = 1e-3f;
    // Расстояние идёт по кругу.
    CHECK(glm::length(fixture.spline->pointAt(length) - Vec3(0.0f)) < kNear);
    CHECK(glm::length(fixture.spline->pointAt(length + 1.0f) - fixture.spline->pointAt(1.0f)) < kNear);
    const Vec3 before = fixture.spline->tangentAt(length - kEpsilon);
    const Vec3 after = fixture.spline->tangentAt(kEpsilon);
    CHECK(glm::dot(before, after) > 0.999f);
    // Рамка не закрутилась вокруг кривой за круг: верх у стыка тот же.
    CHECK(glm::dot(fixture.spline->upAt(length - kEpsilon), fixture.spline->upAt(kEpsilon)) > 0.999f);
}

TEST_CASE("Spline: between two Linear points it is straight, Free uses its own tangents")
{
    Fixture fixture;
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
        {.position = {10.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
    });
    CHECK(fixture.spline->length() == doctest::Approx(10.0f));
    CHECK(glm::length(fixture.spline->pointAt(2.5f) - Vec3(2.5f, 0.0f, 0.0f)) < kNear);

    // Касательные вверх на выходе и вниз на входе: дуга над прямой.
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Free, .outTangent = {0.0f, 8.0f, 0.0f}},
        {.position = {10.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Free, .inTangent = {0.0f, -8.0f, 0.0f}},
    });
    CHECK(fixture.spline->pointAt(fixture.spline->length() * 0.5f).y > 1.0f);
    CHECK(glm::dot(fixture.spline->tangentAt(0.0f), Vec3(0.0f, 1.0f, 0.0f)) > 0.99f);
}

TEST_CASE("Spline: the frame does not twist by itself on a loop, roll turns it around the curve")
{
    Fixture fixture;
    // Мёртвая петля: кривая поднимается и проходит над собой.
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {0.0f, 0.0f, -8.0f}},
        {.position = {0.0f, 6.0f, -12.0f}},
        {.position = {1.0f, 10.0f, -8.0f}},
        {.position = {2.0f, 6.0f, -4.0f}},
        {.position = {2.0f, 0.0f, -8.0f}},
        {.position = {2.0f, 0.0f, -16.0f}},
    });
    const float length = fixture.spline->length();
    constexpr int kSteps = 400;
    float worstTurn = 1.0f;
    Vec3 previous = fixture.spline->upAt(0.0f);
    for (int i = 1; i <= kSteps; ++i) {
        const float distance = length * static_cast<float>(i) / static_cast<float>(kSteps);
        const Vec3 up = fixture.spline->upAt(distance);
        // Верх всегда поперёк кривой и меняется плавно.
        CHECK(std::abs(glm::dot(up, fixture.spline->tangentAt(distance))) < 1e-3f);
        worstTurn = std::min(worstTurn, glm::dot(up, previous));
        previous = up;
    }
    CHECK(worstTurn > 0.99f);
    // Наверху петли кривая идёт назад вверх ногами: верх смотрит вниз.
    CHECK(fixture.spline->upAt(fixture.spline->nearestDistance(Vec3(1.0f, 10.0f, -8.0f))).y < -0.9f);

    // Крен 90 градусов в точке: верх повёрнут вокруг кривой на четверть.
    std::vector<SplinePoint> flat = {
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {0.0f, 0.0f, -10.0f}, .roll = 90.0f},
        {.position = {0.0f, 0.0f, -20.0f}},
    };
    fixture.spline->setPoints(flat);
    const Vec3 rolled = fixture.spline->upAt(10.0f);
    CHECK(std::abs(rolled.y) < 1e-3f);
    CHECK(std::abs(rolled.x) == doctest::Approx(1.0f).epsilon(1e-3));
    CHECK(fixture.spline->upAt(0.0f).y == doctest::Approx(1.0f).epsilon(1e-3));
}

TEST_CASE("Spline: a point inserted or removed and the scale of the node change the curve")
{
    Fixture fixture;
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
        {.position = {10.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
    });
    fixture.spline->insertPoint(1, {.position = {5.0f, 0.0f, 5.0f}, .tangent = SplineTangent::Linear});
    REQUIRE(fixture.spline->points().size() == 3);
    CHECK(fixture.spline->length() == doctest::Approx(2.0f * std::sqrt(50.0f)).epsilon(1e-4));
    fixture.spline->removePoint(1);
    CHECK(fixture.spline->length() == doctest::Approx(10.0f));
    // Узел вдвое больше - кривая вдвое длиннее: запросы в мире.
    fixture.node->transform().setScale(Vec3(2.0f));
    fixture.scene.updateTransforms();
    CHECK(fixture.spline->length() == doctest::Approx(20.0f));
}

TEST_CASE("Spline: a path mover on a curved spline keeps its speed at any frame rate and faces along the curve")
{
    constexpr float kSpeed = 3.0f;
    for (const float fps : {20.0f, 60.0f, 144.0f, 240.0f}) {
        CAPTURE(fps);
        Fixture fixture;
        fixture.scene.setPlaying(true);
        fixture.spline->setPoints(snake());
        auto& mover = fixture.scene.root()->addChild<Node3D>("Cart");
        auto& path = mover.addComponent<PathMover>();
        path.setSpline({fixture.node->id(), fixture.spline->id()});
        path.setMode(PathMode::Once);
        path.setEasing(Easing::Linear);
        path.setRotate(true);
        path.setSpeed(kSpeed);
        const float delta = 1.0f / fps;
        fixture.scene.advance(delta);
        Vec3 previous = mover.worldPosition();
        float slowest = std::numeric_limits<float>::max();
        float fastest = 0.0f;
        // Шаги - внутри пути, в окне в несколько секунд.
        const int frames = static_cast<int>(fps * fixture.spline->length() / kSpeed * 0.9f);
        for (int i = 0; i < frames; ++i) {
            fixture.scene.advance(delta);
            const float speed = glm::length(mover.worldPosition() - previous) / delta;
            slowest = std::min(slowest, speed);
            fastest = std::max(fastest, speed);
            previous = mover.worldPosition();
            const float distance = fixture.spline->nearestDistance(previous);
            CHECK(glm::dot(mover.worldForward(), fixture.spline->tangentAt(distance)) > 0.99f);
        }
        CHECK(slowest > kSpeed * 0.97f);
        CHECK(fastest < kSpeed * 1.01f);
    }
}

TEST_CASE("Spline: a path mover goes round a closed spline through the seam")
{
    Fixture fixture;
    fixture.scene.setPlaying(true);
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {6.0f, 0.0f, 0.0f}},
        {.position = {6.0f, 0.0f, -6.0f}},
        {.position = {0.0f, 0.0f, -6.0f}},
    });
    fixture.spline->setClosed(true);
    auto& mover = fixture.scene.root()->addChild<Node3D>("Cart");
    auto& path = mover.addComponent<PathMover>();
    path.setSpline({fixture.node->id(), fixture.spline->id()});
    path.setMode(PathMode::Loop);
    path.setEasing(Easing::Linear);
    path.setSpeed(4.0f);
    std::vector<int> arrived;
    path.onArrived
        .connect(
            path,
            [&](int point) {
                arrived.push_back(point);
            }
        )
        .release();
    constexpr float kFrame = 1.0f / 60.0f;
    float farthest = 0.0f;
    const int frames = static_cast<int>(fixture.spline->length() / 4.0f * 1.2f / kFrame);
    for (int i = 0; i < frames; ++i) {
        fixture.scene.advance(kFrame);
        // Всё время на кривой.
        const Vec3 at = mover.worldPosition();
        farthest = std::max(farthest, glm::length(fixture.spline->pointAt(fixture.spline->nearestDistance(at)) - at));
    }
    CHECK(farthest < 1e-2f);
    REQUIRE(arrived.size() >= 4);
    CHECK(arrived[0] == 1);
    CHECK(arrived[3] == 0);
}

TEST_CASE("Spline: a follow camera on a track stands at the point of the track nearest to its offset place")
{
    Fixture fixture;
    fixture.scene.setPlaying(true);
    fixture.spline->setPoints({
        {.position = {-10.0f, 3.0f, 5.0f}, .tangent = SplineTangent::Linear},
        {.position = {10.0f, 3.0f, 5.0f}, .tangent = SplineTangent::Linear},
    });
    auto& target = fixture.scene.root()->addChild<Node3D>("Runner");
    target.transform().setPosition({4.0f, 0.0f, 0.0f});
    auto& rig = fixture.scene.root()->addChild<Node3D>("Dolly");
    auto& camera = rig.addComponent<FollowCamera>();
    camera.setTarget({target.id()});
    camera.setOffset({0.0f, 2.0f, 6.0f});
    camera.setOffsetSpace(FollowSpace::World);
    camera.setTrack({fixture.node->id(), fixture.spline->id()});
    fixture.scene.advance(1.0f / 60.0f);
    // Место со сдвигом - (4, 2, 6); ближайшая точка рельса - (4, 3, 5).
    CHECK(glm::length(rig.worldPosition() - Vec3(4.0f, 3.0f, 5.0f)) < 1e-2f);
    CHECK(glm::dot(rig.worldForward(), glm::normalize(target.worldPosition() - rig.worldPosition())) > 0.99f);
}

namespace {

// Проект с префабом столба Post.yprefab (куб) и сцена со сплайном.
struct ProjectFixture {
    ProjectFixture()
        : directory(test::freshDirectory("splines"))
    {
        REQUIRE(Project::create(directory, "Game", registry));
        project = Project::open(directory, registry);
        REQUIRE(project);
        {
            Scene prefab{services};
            prefab.createRoot<Node3D>("Post").addComponent<MeshRenderer>().setMesh({builtin::kCubeMesh});
            REQUIRE(serializer.save(prefab, directory / "Post.yprefab"));
        }
        post = project->resources().add("Post.yprefab");
        addImportLoaders(services.resources());
        services.setProject(&*project);
        scene = std::make_unique<Scene>(services);
        scene->createRoot<Node3D>("Root");
        node = &scene->root()->addChild<Node3D>("Road");
        spline = &node->addComponent<Spline>();
    }

    ~ProjectFixture()
    {
        scene.reset();
        services.setProject(nullptr);
    }

    fs::path directory;
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    std::optional<Project> project;
    Input input;
    EngineServices services{input, registry};
    ResourceId post = 0;
    std::unique_ptr<Scene> scene;
    Node3D* node = nullptr;
    Spline* spline = nullptr;
};

std::vector<SplinePoint> straight(float length)
{
    return {
        {.position = {0.0f, 0.0f, 0.0f}, .tangent = SplineTangent::Linear},
        {.position = {0.0f, 0.0f, -length}, .tangent = SplineTangent::Linear},
    };
}

} // namespace

TEST_CASE("Spline mesh: a straight 1 m mesh repeated along a 10 m spline gives 10 copies, Stretch gives one")
{
    const MeshData cube = makeCube();
    Fixture fixture;
    fixture.spline->setPoints(straight(10.0f));
    int copies = 0;
    const MeshData road = bendAlongSpline(cube, *fixture.spline, SplineMeshMode::Repeat, &copies);
    CHECK(copies == 10);
    CHECK(road.vertices.size() == cube.vertices.size() * 10);
    CHECK(road.indices.size() == cube.indices.size() * 10);
    REQUIRE(road.submeshes.size() == cube.submeshes.size());
    CHECK(road.bounds.min.z == doctest::Approx(-10.0f));
    CHECK(road.bounds.max.z == doctest::Approx(0.0f));
    // Поперёк - тот же размер, что у куба.
    CHECK(road.bounds.max.x - road.bounds.min.x == doctest::Approx(1.0f));

    const MeshData stretched = bendAlongSpline(cube, *fixture.spline, SplineMeshMode::Stretch, &copies);
    CHECK(copies == 1);
    CHECK(stretched.bounds.min.z == doctest::Approx(-10.0f));

    // Плита 4 м шириной, 0.2 м толщиной, куски по 2 м.
    const MeshData slab = bendAlongSpline(cube, *fixture.spline, SplineMeshMode::Repeat, &copies, {4.0f, 0.2f, 2.0f});
    CHECK(copies == 5);
    CHECK(slab.bounds.max.x - slab.bounds.min.x == doctest::Approx(4.0f));
    CHECK(slab.bounds.max.y - slab.bounds.min.y == doctest::Approx(0.2f));
}

TEST_CASE("Spline mesh: bent vertices stay on the side of the curve where they were")
{
    const MeshData cube = makeCube();
    Fixture fixture;
    // Поворот налево по дуге.
    fixture.spline->setPoints({
        {.position = {0.0f, 0.0f, 0.0f}},
        {.position = {0.0f, 0.0f, -6.0f}},
        {.position = {-6.0f, 0.0f, -12.0f}},
    });
    const MeshData road = bendAlongSpline(cube, *fixture.spline, SplineMeshMode::Repeat);
    REQUIRE_FALSE(road.vertices.empty());
    const std::size_t perCopy = cube.vertices.size();
    for (std::size_t i = 0; i < road.vertices.size(); ++i) {
        const Vec3& source = cube.vertices[i % perCopy].position;
        const Vec3& bent = road.vertices[i].position;
        const float distance = fixture.spline->nearestDistance(bent);
        const Vec3 right = glm::cross(fixture.spline->tangentAt(distance), fixture.spline->upAt(distance));
        const Vec3 offset = bent - fixture.spline->pointAt(distance);
        CAPTURE(i);
        CHECK(glm::dot(offset, right) * source.x > 0.0f);
        CHECK(glm::dot(offset, fixture.spline->upAt(distance)) * source.y > 0.0f);
    }
}

TEST_CASE("Spline mesh: the component draws the bent mesh and rebuilds when the spline changes")
{
    Fixture fixture;
    fixture.node->addComponent<MeshRenderer>();
    fixture.spline->setPoints(straight(4.0f));
    auto& mesh = fixture.node->addComponent<SplineMesh>();
    mesh.setSourceMesh({builtin::kCubeMesh});
    CHECK(mesh.copies() == 4);
    CHECK(fixture.node->getComponent<MeshRenderer>()->runtimeMesh().id != 0);
    fixture.spline->setPoints(straight(7.0f));
    CHECK(mesh.copies() == 7);
}

TEST_CASE("Spline scatter: prefabs stand a step apart along the curve, are not saved and follow the spline")
{
    ProjectFixture fixture;
    fixture.spline->setPoints(straight(10.0f));
    auto& scatter = fixture.node->addComponent<SplineScatter>();
    scatter.setSpacing(2.5f);
    scatter.setPrefab({fixture.post});
    REQUIRE(scatter.instances().size() == 5);
    fixture.scene->updateTransforms();
    std::vector<Vec3> placed;
    for (const NodeId id : scatter.instances()) {
        auto* post = dynamic_cast<Node3D*>(fixture.scene->find(id));
        REQUIRE(post);
        CHECK(post->generated());
        CHECK(post->parent() == fixture.node);
        placed.push_back(post->worldPosition());
    }
    for (std::size_t i = 1; i < placed.size(); ++i) {
        CHECK(glm::length(placed[i] - placed[i - 1]) == doctest::Approx(2.5f).epsilon(1e-3));
    }
    // В файл сцены расставленное не пишется.
    REQUIRE(fixture.serializer.save(*fixture.scene, fixture.directory / "Level.yscene"));
    const std::string text = *platform::readFile(fixture.directory / "Level.yscene");
    CHECK(text.find("\"Post\"") == std::string::npos);
    // Сплайн длиннее - экземпляров больше, прежние убраны.
    fixture.spline->setPoints(straight(20.0f));
    CHECK(scatter.instances().size() == 9);
    std::size_t children = 0;
    for (const auto& child : fixture.node->children()) {
        children += child->generated() ? 1 : 0;
    }
    CHECK(children == 9);
}

TEST_CASE("Plane grid: a 1 x 1 plane of cells facing up, Create > Mesh puts a built-in mesh where the view looks")
{
    const MeshData grid = makePlaneGrid(4);
    CHECK(grid.vertices.size() == 25);
    CHECK(grid.indices.size() == 4 * 4 * 6);
    CHECK(grid.bounds.max.x - grid.bounds.min.x == doctest::Approx(1.0f));
    for (std::size_t i = 0; i < grid.indices.size(); i += 3) {
        const Vec3& a = grid.vertices[grid.indices[i]].position;
        const Vec3& b = grid.vertices[grid.indices[i + 1]].position;
        const Vec3& c = grid.vertices[grid.indices[i + 2]].position;
        CHECK(glm::cross(b - a, c - a).y > 0.0f);
    }
    // Плоскость - та же сетка из одной клетки.
    CHECK(makePlane().vertices.size() == 4);

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    editor::EditorSession session{services, serializer, gameModule};
    REQUIRE(session.editing().createNode(*registry.find("Node3D"), nullptr));
    session.setViewRay({Vec3(2.0f, 5.0f, -3.0f), Vec3(0.0f, -1.0f, 0.0f)});
    auto* water = dynamic_cast<Node3D*>(
        editor::createBuiltinMesh(session, builtin::kPlaneGridMesh, editor::SnapSettings{})
    );
    REQUIRE(water);
    CHECK(water->name() == "Plane Grid");
    CHECK(water->getComponent<MeshRenderer>()->mesh().id == builtin::kPlaneGridMesh);
    session.scene().updateTransforms();
    CHECK(glm::length(water->worldPosition() - Vec3(2.0f, 0.0f, -3.0f)) < 1e-4f);
}

TEST_CASE("Generated nodes: a click on one selects the owner")
{
    ProjectFixture fixture;
    fixture.spline->setPoints(straight(4.0f));
    auto& scatter = fixture.node->addComponent<SplineScatter>();
    scatter.setPrefab({fixture.post});
    REQUIRE_FALSE(scatter.instances().empty());
    fixture.scene->updateTransforms();
    auto* post = dynamic_cast<Node3D*>(fixture.scene->find(scatter.instances().front()));
    REQUIRE(post);
    const Vec3 above = post->worldPosition() + Vec3(0.0f, 5.0f, 0.0f);
    CHECK(editor::pickNode(*fixture.scene, {above, Vec3(0.0f, -1.0f, 0.0f)}) == fixture.node->id());
}

TEST_CASE("Spline editing: a point inserted on the curve keeps its shape")
{
    Fixture fixture;
    fixture.spline->setPoints(snake());
    const float length = fixture.spline->length();
    std::vector<Vec3> before;
    constexpr int kSamples = 60;
    for (int i = 0; i <= kSamples; ++i) {
        before.push_back(fixture.spline->pointAt(length * static_cast<float>(i) / static_cast<float>(kSamples)));
    }
    const std::size_t index = editor::insertPointOnCurve(*fixture.spline, length * 0.3f);
    REQUIRE(fixture.spline->points().size() == 5);
    CHECK(glm::length(fixture.spline->points()[index].position - before[18]) < 1e-2f);
    CHECK(fixture.spline->length() == doctest::Approx(length).epsilon(1e-3));
    for (std::size_t i = 0; i < before.size(); ++i) {
        CAPTURE(i);
        const Vec3 on = fixture.spline->pointAt(fixture.spline->nearestDistance(before[i]));
        CHECK(glm::length(on - before[i]) < 1e-3f);
    }
}

TEST_CASE("Spline editing: a tangent handle makes the point Free and smooth, Alt keeps in and out apart")
{
    Fixture fixture;
    fixture.spline->setPoints(snake());
    const Vec3 in = fixture.spline->inTangentOf(1);
    editor::setPointTangent(*fixture.spline, 1, Vec3(0.0f, 5.0f, 0.0f));
    CHECK(fixture.spline->points()[1].tangent == SplineTangent::Free);
    CHECK(fixture.spline->inTangentOf(1) == Vec3(0.0f, 5.0f, 0.0f));
    fixture.spline->setPoints(snake());
    editor::setPointTangent(*fixture.spline, 1, Vec3(0.0f, 5.0f, 0.0f), true);
    CHECK(fixture.spline->outTangentOf(1) == Vec3(0.0f, 5.0f, 0.0f));
    CHECK(glm::length(fixture.spline->inTangentOf(1) - in) < 1e-5f);
}

TEST_CASE("Spline editing: Create > Spline puts a spline where the view looks, a moved point is undone in one step")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    editor::EditorSession session{services, serializer, gameModule};
    REQUIRE(session.editing().createNode(*registry.find("Node3D"), nullptr));
    session.setViewRay({Vec3(1.0f, 5.0f, 2.0f), Vec3(0.0f, -1.0f, 0.0f)});
    Node3D* node = editor::createSpline(session, editor::SnapSettings{});
    REQUIRE(node);
    auto* spline = node->getComponent<Spline>();
    REQUIRE(spline);
    CHECK(spline->points().size() == 3);
    session.scene().updateTransforms();
    CHECK(glm::length(spline->pointAt(0.0f) - Vec3(1.0f, 0.0f, 2.0f)) < 1e-4f);

    // Как гизмо: снимок, точка сдвинута, одна правка в историю.
    const editor::ComponentSnapshot before(registry, *spline);
    std::vector<SplinePoint> moved = spline->points();
    moved[1].position = {3.0f, 1.0f, -2.0f};
    spline->setPoints(moved);
    REQUIRE(session.editing().commitComponentEdit(*spline, before));
    REQUIRE(session.undo());
    CHECK(spline->points()[1].position == Vec3(0.0f, 0.0f, -4.0f));
    REQUIRE(session.redo());
    CHECK(spline->points()[1].position == Vec3(3.0f, 1.0f, -2.0f));
}
