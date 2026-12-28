#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/camera/FollowCamera.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/gameplay/PathMover.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/splines/Spline.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace yqlora;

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
