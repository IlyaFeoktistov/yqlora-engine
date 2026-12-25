#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AcousticScene.hpp>
#include <yqlora/audio/Acoustics.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/audio/ReverbBake.hpp>
#include <yqlora/audio/ReverbProbes.hpp>
#include <yqlora/audio/ReverbZone.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsWorld.hpp>

#include <atomic>
#include <string>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Короткий щелчок: после него слышен только отзвук.
constexpr float kClickSeconds = 0.05f;
// Средняя полоса Steam Audio (800 Гц - 8 кГц): там материалы различаются сильнее всего.
constexpr float kClickTone = 4000.0f;
constexpr float kWallThickness = 0.5f;

struct RoomFixture : AudioFixture {
    // Закрытая коробка размером size вокруг слушателя: шесть стен.
    void room(float size, AcousticPreset preset)
    {
        PhysicsMaterialData material;
        material.acoustic = preset;
        const Ref<PhysicsMaterialData> surface{services.resources().addRuntime(material)};
        const float half = size * 0.5f;
        const Vec3 axes[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
        int index = 0;
        for (const Vec3& axis : axes) {
            for (const float side : {-1.0f, 1.0f}) {
                auto& wall = scene.root()->addChild<Node3D>("Wall " + std::to_string(index++));
                wall.transform().setPosition(axis * side * (half + kWallThickness * 0.5f));
                auto& box = wall.addComponent<BoxCollider>();
                box.setSize(Vec3(size + 2.0f * kWallThickness) - axis * (size + kWallThickness));
                box.setMaterial(surface);
            }
        }
    }

    // Доля звука, пришедшая позже щелчка: громкость хвоста отзвука.
    float tailShare()
    {
        scene.system<AudioWorld>()->simulateReflectionsNow();
        AudioSource& click = source("Click", {1.0f, 0.0f, -1.0f}, clip(kClickSeconds, kClickTone));
        click.play();
        const float early = run(0.15f).total();
        const float late = run(0.6f).total();

        return late / (early + late);
    }

    // Пробы в коробке size с центром в center, запечённые по стенам сцены.
    ReverbProbes& bakedProbes(const Vec3& center, const Vec3& size)
    {
        auto& node = scene.root()->addChild<Node3D>("Probes");
        node.transform().setPosition(center);
        auto& probes = node.addComponent<ReverbProbes>();
        probes.size = size;
        scene.advance(kFrame);
        const Acoustics& acoustics = services.audio().acoustics();
        PhysicsWorld& physics = *scene.system<PhysicsWorld>();
        AcousticSceneData geometry = buildAcousticScene(acoustics.context(), [&](const auto& visit) {
            physics.forEachStaticTriangle(AudioSettings{}.occlusionLayers(), visit);
        });
        const std::atomic<bool> cancel{false};
        auto data = bakeReverbProbes(acoustics, geometry, {probes.volume(), probes.spacing, probes.height}, cancel);
        geometry.release();
        REQUIRE(data);
        CHECK(data->probeCount > 0);
        probes.data = Ref<ReverbProbesAsset>{services.resources().addRuntime(std::move(*data))};

        return probes;
    }

    ReverbZone& zone(const std::string& name, const Vec3& position, const ZoneShape& shape, const ReverbPreset& preset)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        auto& result = node.addComponent<ReverbZone>();
        result.shape = shape;
        result.preset = preset;

        return result;
    }

    // Звучание зон там, где слушатель окажется в следующем кадре.
    const ReverbPreset& zoneAt(const Vec3& position)
    {
        ear->transform().setPosition(position);
        scene.advance(kFrame);

        return scene.system<AudioWorld>()->zoneReverb();
    }
};

constexpr ZoneShape kEverywhere{.type = ZoneShapeType::Global};
// Хвост без эха и без посчитанного отзвука.
constexpr ReverbPreset kHall{.computed = 0.0f, .level = 1.0f, .decay = 3.0f};

} // namespace

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: outdoors without walls there is no tail")
{
    CHECK(tailShare() < 0.01f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: the tail in a large stone box is longer than in a small one")
{
    room(4.0f, AcousticPreset::Stone);
    const float small = tailShare();
    CHECK(small > 0.01f);

    RoomFixture large;
    large.room(30.0f, AcousticPreset::Stone);
    CHECK(large.tailShare() > small * 1.5f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: a box of Fabric rings shorter than one of Stone")
{
    room(12.0f, AcousticPreset::Stone);
    const float stone = tailShare();

    RoomFixture soft;
    soft.room(12.0f, AcousticPreset::Fabric);
    CHECK(soft.tailShare() < stone * 0.5f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: a reverb zone blends by its distance")
{
    const Vec3 centre{10.0f, 0.0f, 0.0f};
    zone("Cave", centre, {.type = ZoneShapeType::Sphere, .radius = 2.0f, .blendDistance = 4.0f}, kHall);

    const ReverbPreset& inside = zoneAt(centre);
    CHECK(inside == kHall);

    // На половине края: громкости - на полпути, характер - зоны.
    const ReverbPreset& edge = zoneAt(centre + Vec3(4.0f, 0.0f, 0.0f));
    CHECK(edge.level == doctest::Approx(0.5f));
    CHECK(edge.computed == doctest::Approx(0.5f));
    CHECK(edge.decay == doctest::Approx(kHall.decay));

    CHECK(zoneAt(centre + Vec3(7.0f, 0.0f, 0.0f)) == kNoReverbZone);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: the reverb zone of the higher priority wins")
{
    ReverbZone& high = zone("High", {}, kEverywhere, {.decay = 6.0f});
    high.priority = 2;
    ReverbZone& low = zone("Low", {}, kEverywhere, {.decay = 1.0f});
    low.priority = 1;
    CHECK(zoneAt({}).decay == doctest::Approx(6.0f));

    // На половине веса верхняя зона делит характер с нижней.
    high.weight = 0.5f;
    CHECK(zoneAt({}).decay == doctest::Approx(3.5f));
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: a reverb zone rings outdoors where nothing reflects")
{
    zone("Hall", {}, kEverywhere, kHall);
    CHECK(tailShare() > 0.1f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: a reverb zone with computed 0 replaces the computed reverb")
{
    room(30.0f, AcousticPreset::Stone);
    const float computed = tailShare();

    RoomFixture replaced;
    replaced.room(30.0f, AcousticPreset::Stone);
    replaced.zone("Dry", {}, kEverywhere, {.computed = 0.0f, .level = 0.0f});
    CHECK(replaced.tailShare() < computed * 0.1f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: the echo of a reverb zone repeats the sound after its delay")
{
    zone("Canyon", {}, kEverywhere, {.level = 0.0f, .echoLevel = 1.0f, .echoDelay = 0.3f, .echoFeedback = 0.0f});
    scene.system<AudioWorld>()->simulateReflectionsNow();
    AudioSource& click = source("Click", {1.0f, 0.0f, -1.0f}, clip(kClickSeconds, kClickTone));
    click.play();
    run(0.15f);
    const float gap = run(0.1f).total();
    const float echo = run(0.15f).total();
    CHECK(echo > gap * 10.0f);
    CHECK(echo > 1.0f);
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: baked probes sound as the live reverb at a probe")
{
    constexpr float kRoom = 12.0f;
    // Уши на высоте проб над полом.
    const Vec3 atProbe{0.0f, -kRoom * 0.5f + kDefaultProbeHeight, 0.0f};
    room(kRoom, AcousticPreset::Stone);
    ear->transform().setPosition(atProbe);
    const float live = tailShare();
    CHECK_FALSE(scene.system<AudioWorld>()->reverbBaked());

    RoomFixture baked;
    baked.room(kRoom, AcousticPreset::Stone);
    baked.ear->transform().setPosition(atProbe);
    baked.bakedProbes({}, Vec3(kRoom));
    const float fromProbes = baked.tailShare();
    CHECK(baked.scene.system<AudioWorld>()->reverbBaked());
    CHECK(fromProbes == doctest::Approx(live).epsilon(0.3));
}

TEST_CASE_FIXTURE(RoomFixture, "Audio reverb: outside the box of the probes the live reverb runs")
{
    constexpr float kRoom = 12.0f;
    room(kRoom, AcousticPreset::Stone);
    ear->transform().setPosition({0.0f, -kRoom * 0.5f + kDefaultProbeHeight, 0.0f});
    ReverbProbes& probes = bakedProbes({}, Vec3(kRoom));
    // Коробку уносят от слушателя: пробы есть, но не здесь.
    static_cast<Node3D*>(probes.owner())->transform().setPosition({100.0f, 0.0f, 0.0f});
    CHECK(tailShare() > 0.01f);
    CHECK_FALSE(scene.system<AudioWorld>()->reverbBaked());
}
