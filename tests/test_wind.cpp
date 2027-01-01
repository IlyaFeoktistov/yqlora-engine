#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/debug/DebugLines.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/scene/GameTime.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>
#include <yqlora/wind/WindSystem.hpp>
#include <yqlora/wind/WindZone.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr float kSpeed = 5.0f;
constexpr float kNear = 1e-4f;
// Окно, за которое смотрим порывы, и их частота: в окне хотя бы один подъём
// и спад.
constexpr float kWindowSeconds = 6.0f;
constexpr float kTestGustsPerMinute = 30.0f;
constexpr float kSampleStep = 0.05f;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    // Ровный ветер без порывов и турбулентности.
    WindZone& zone(const std::string& name, const Vec3& position = Vec3(0.0f))
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        auto& result = node.addComponent<WindZone>();
        result.speed = kSpeed;
        result.turbulence = 0.0f;
        result.gustStrength = 0.0f;
        scene.updateTransforms();

        return result;
    }

    WindSystem& wind()
    {
        return *scene.system<WindSystem>();
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
};

bool near(const Vec3& a, const Vec3& b, float tolerance = kNear)
{
    return glm::length(a - b) <= tolerance;
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Wind: without zones there is no wind")
{
    CHECK(wind().velocityAt(Vec3(3.0f, 1.0f, -2.0f)) == Vec3(0.0f));
}

TEST_CASE_FIXTURE(Fixture, "Wind: a global zone blows its speed along the node forward axis")
{
    WindZone& global = zone("Global", Vec3(100.0f, 0.0f, 0.0f));
    CHECK(near(wind().velocityAt(Vec3(-40.0f, 3.0f, 7.0f)), Vec3(0.0f, 0.0f, -kSpeed)));

    // Повёрнутый на 90 градусов вокруг Y узел смотрит вдоль -X.
    static_cast<Node3D*>(global.owner())->transform().setRotationDegrees(Vec3(0.0f, 90.0f, 0.0f));
    scene.updateTransforms();
    CHECK(near(wind().velocityAt(Vec3(0.0f)), Vec3(-kSpeed, 0.0f, 0.0f)));

    global.speed = -kSpeed;
    CHECK(near(wind().velocityAt(Vec3(0.0f)), Vec3(kSpeed, 0.0f, 0.0f)));
}

TEST_CASE_FIXTURE(Fixture, "Wind: a sphere zone fades to nothing over its blend distance")
{
    WindZone& sphere = zone("Sphere");
    sphere.shape = {.type = ZoneShapeType::Sphere, .radius = 4.0f, .blendDistance = 2.0f};

    CHECK(near(wind().velocityAt(Vec3(3.0f, 0.0f, 0.0f)), Vec3(0.0f, 0.0f, -kSpeed)));
    CHECK(near(wind().velocityAt(Vec3(5.0f, 0.0f, 0.0f)), Vec3(0.0f, 0.0f, -kSpeed * 0.5f)));
    CHECK(wind().velocityAt(Vec3(6.0f, 0.0f, 0.0f)) == Vec3(0.0f));
    CHECK(wind().velocityAt(Vec3(0.0f, 0.0f, 20.0f)) == Vec3(0.0f));
}

TEST_CASE_FIXTURE(Fixture, "Wind: zones add up and a disabled zone does not blow")
{
    zone("First");
    WindZone& second = zone("Second");
    second.speed = 2.0f;
    CHECK(near(wind().velocityAt(Vec3(1.0f)), Vec3(0.0f, 0.0f, -kSpeed - 2.0f)));

    second.setEnabled(false);
    CHECK(near(wind().velocityAt(Vec3(1.0f)), Vec3(0.0f, 0.0f, -kSpeed)));
}

TEST_CASE_FIXTURE(Fixture, "Wind: a radial zone blows out from its center, a negative one pulls in")
{
    const Vec3 center(10.0f, 2.0f, 0.0f);
    WindZone& blast = zone("Blast", center);
    blast.radial = true;

    CHECK(near(wind().velocityAt(center + Vec3(3.0f, 0.0f, 0.0f)), Vec3(kSpeed, 0.0f, 0.0f)));
    CHECK(near(wind().velocityAt(center + Vec3(0.0f, -2.0f, 0.0f)), Vec3(0.0f, -kSpeed, 0.0f)));

    blast.speed = -kSpeed;
    CHECK(near(wind().velocityAt(center + Vec3(0.0f, 0.0f, 4.0f)), Vec3(0.0f, 0.0f, -kSpeed)));
}

TEST_CASE("Wind: gusts with one seed repeat, rise and fall and stay within gustStrength")
{
    Fixture first;
    Fixture second;
    for (Fixture* fixture : {&first, &second}) {
        WindZone& gusty = fixture->zone("Gusty");
        gusty.gustStrength = 0.5f;
        gusty.gustFrequency = kTestGustsPerMinute;
        gusty.setSeed(7);
    }
    const Vec3 point(3.0f, 1.0f, -4.0f);
    float strongest = 0.0f;
    float calmest = kSpeed * 2.0f;
    for (float time = 0.0f; time < kWindowSeconds; time += kSampleStep) {
        const Vec3 velocity = first.wind().velocityAt(point, time);
        CHECK(velocity == second.wind().velocityAt(point, time));
        const float speed = glm::length(velocity);
        CHECK(speed >= kSpeed - kNear);
        CHECK(speed <= kSpeed * 1.5f + kNear);
        strongest = std::max(strongest, speed);
        calmest = std::min(calmest, speed);
    }
    // За окно порыв пришёл и ушёл.
    CHECK(strongest > kSpeed * 1.1f);
    CHECK(calmest < kSpeed * 1.05f);
}

TEST_CASE_FIXTURE(Fixture, "Wind: a point downwind gets the same gust later by distance over speed")
{
    WindZone& gusty = zone("Gusty");
    gusty.gustStrength = 1.0f;
    gusty.gustFrequency = kTestGustsPerMinute;
    const Vec3 upwind(2.0f, 0.0f, 0.0f);
    const float distance = 15.0f;
    const Vec3 downwind = upwind + Vec3(0.0f, 0.0f, -distance);
    for (float time = 0.0f; time < kWindowSeconds; time += kSampleStep * 4.0f) {
        const Vec3 early = wind().velocityAt(upwind, time);
        const Vec3 late = wind().velocityAt(downwind, time + distance / kSpeed);
        CHECK(near(early, late, 1e-3f));
    }
}

TEST_CASE_FIXTURE(Fixture, "Wind: turbulence turns the direction by up to its share of the speed")
{
    WindZone& turbulent = zone("Turbulent");
    turbulent.turbulence = 0.4f;
    bool turned = false;
    for (float time = 0.0f; time < kWindowSeconds; time += kSampleStep * 4.0f) {
        const Vec3 velocity = wind().velocityAt(Vec3(1.0f, 2.0f, 3.0f), time);
        const Vec3 wander = velocity - Vec3(0.0f, 0.0f, -kSpeed);
        // Три составляющие шума, каждая не больше доли скорости.
        CHECK(glm::length(wander) <= kSpeed * 0.4f * std::sqrt(3.0f) + kNear);
        turned = turned || glm::length(wander) > kSpeed * 0.05f;
    }
    CHECK(turned);
}

TEST_CASE_FIXTURE(Fixture, "Wind: on pause the gusts stand still, unscaled time goes on")
{
    WindZone& gusty = zone("Gusty");
    gusty.gustStrength = 1.0f;
    gusty.gustFrequency = kTestGustsPerMinute;
    gusty.turbulence = 0.5f;
    for (int i = 0; i < 30; ++i) {
        scene.advance(kFrame);
    }
    scene.time().setScale(0.0f);
    const double unscaled = scene.time().unscaledElapsed();
    const Vec3 point(4.0f, 0.0f, 1.0f);
    const Vec3 paused = wind().velocityAt(point);
    for (int i = 0; i < 60; ++i) {
        scene.advance(kFrame);
    }
    CHECK(wind().velocityAt(point) == paused);
    CHECK(scene.time().unscaledElapsed() > unscaled + 0.5);
}

TEST_CASE_FIXTURE(Fixture, "Wind: the field channel draws arrows around the viewer only when shown")
{
    zone("Global");
    const DebugChannels field{std::string(kWindFieldDebugChannel)};
    const DebugChannels none;

    DebugLines hidden;
    scene.drawDebug(hidden, {none, Vec3(0.0f)});
    CHECK(hidden.tested().empty());

    DebugLines shown;
    const Vec3 viewer(200.0f, 5.0f, -60.0f);
    scene.drawDebug(shown, {field, viewer});
    REQUIRE_FALSE(shown.tested().empty());
    // Стрелки - вокруг зрителя, а не у начала мира.
    CHECK(std::ranges::all_of(shown.tested(), [&](const DebugVertex& vertex) {
        return glm::length(vertex.position - viewer) < 60.0f;
    }));

    DebugChannels channels;
    scene.system<WindSystem>()->addDebugChannels(channels);
    CHECK(channels.contains(kWindFieldDebugChannel));
}

TEST_CASE_FIXTURE(
    Fixture,
    "Wind: the frame takes the global zones first, then the nearest to the camera, up to the limit"
)
{
    const Vec3 camera(0.0f, 0.0f, 0.0f);
    const int spheres = static_cast<int>(kMaxWindZones) + 3;
    for (int i = 0; i < spheres; ++i) {
        // Дальние - первыми, чтобы порядок входа в сцену не совпал с ответом.
        WindZone& sphere = zone("Sphere" + std::to_string(i), Vec3(100.0f - 8.0f * static_cast<float>(i), 0.0f, 0.0f));
        sphere.shape = {.type = ZoneShapeType::Sphere, .radius = 1.0f, .blendDistance = 0.0f};
    }
    WindZone& global = zone("Global", Vec3(500.0f));
    scene.updateTransforms();

    const std::vector<WindZoneData> zones = extractWind(wind(), camera);
    REQUIRE(zones.size() == kMaxWindZones);
    CHECK(zones.front().shape.type == ZoneShapeType::Global);
    CHECK(Vec3(zones.front().localToWorld[3]) == static_cast<Node3D*>(global.owner())->worldPosition());
    float previous = 0.0f;
    for (std::size_t i = 1; i < zones.size(); ++i) {
        const float distance = glm::length(Vec3(zones[i].localToWorld[3]) - camera);
        CHECK(distance >= previous);
        previous = distance;
    }
    // Самая дальняя сфера осталась за пределом.
    CHECK(previous < 100.0f - 8.0f * 2.0f + kNear);

    // Выключенная и стоящая зоны в кадр не идут.
    global.setEnabled(false);
    for (WindZone* other : wind().zones()) {
        other->speed = 0.0f;
    }
    CHECK(extractWind(wind(), camera).empty());
}

TEST_CASE("Wind: the edited scene runs its clock while materials animate and stands when they do not")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    editor::EditorSession session{services, serializer, gameModule};
    const GameTime& time = session.scene().time();

    session.update(0.5f, input);
    const double running = time.elapsed();
    CHECK(running > 0.4);

    session.setAnimateMaterials(false);
    session.update(0.5f, input);
    CHECK(time.elapsed() == running);
}
