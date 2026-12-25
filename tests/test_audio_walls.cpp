#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioOcclusion.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>

#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;

namespace {

constexpr float kHighTone = 6000.0f;
constexpr float kLowTone = 150.0f;
// Источник за стеной: слушатель в начале координат, стена посередине.
const Vec3 kBehindWall{0.0f, 0.0f, -6.0f};
const Vec3 kWallCenter{0.0f, 0.0f, -3.0f};
const Vec3 kWallSize{6.0f, 6.0f, 0.3f};

SpatialSound undamped()
{
    SpatialSound sound;
    sound.rolloff = AudioRolloff::Custom;
    sound.rolloffCurve = constantCurve(1.0f);
    sound.airAbsorption = false;

    return sound;
}

struct WallFixture : AudioFixture {
    Node3D& wall(AcousticPreset preset, const Vec3& center = kWallCenter, const Vec3& size = kWallSize)
    {
        PhysicsMaterialData material;
        material.acoustic = preset;
        const ResourceId id = services.resources().addRuntime(material);
        auto& node = scene.root()->addChild<Node3D>("Wall");
        node.transform().setPosition(center);
        auto& box = node.addComponent<BoxCollider>();
        box.setSize(size);
        box.setMaterial(Ref<PhysicsMaterialData>{id});

        return node;
    }

    float heard(float hertz, const Vec3& position = kBehindWall)
    {
        AudioSource& sound = source("Sound", position, clip(1.0f, hertz));
        sound.setSpatialSound(undamped());
        sound.setLoop(true);
        sound.play();
        // Путь через стены сглаживается: даём ему догнать расчёт.
        run(0.5f);
        const float total = run(0.2f).total();
        scene.destroy(*sound.owner());
        tick();

        return total;
    }
};

} // namespace

TEST_CASE_FIXTURE(WallFixture, "Audio walls: a wall between the source and the listener lowers the high band")
{
    const float open = heard(kHighTone);
    REQUIRE(open > kSilence);
    Node3D& stone = wall(AcousticPreset::Generic);
    const float closed = heard(kHighTone);
    CHECK(closed < open * 0.2f);

    // Без стен в проекте (у источника - тоже) звук открыт.
    scene.destroy(stone);
    tick();
    CHECK(heard(kHighTone) == doctest::Approx(open).epsilon(0.05));
}

TEST_CASE_FIXTURE(WallFixture, "Audio walls: a Stone wall lets less through than Wood")
{
    Node3D& wood = wall(AcousticPreset::Wood);
    const float throughWood = heard(kLowTone);
    scene.destroy(wood);
    tick();
    wall(AcousticPreset::Stone);
    const float throughStone = heard(kLowTone);
    CHECK(throughStone > 0.0f);
    CHECK(throughStone < throughWood * 0.5f);
}

TEST_CASE_FIXTURE(WallFixture, "Audio walls: a source half behind a corner is between open and closed")
{
    // Стена закрывает всё левее x = 0; источник ровно на краю.
    wall(AcousticPreset::Stone, {-3.0f, 0.0f, -3.0f}, kWallSize);
    tick();
    const AcousticPath corner = traceAcousticPath(
        scene,
        {.source = kBehindWall, .listener = Vec3(0.0f), .radius = 0.5f}
    );
    CHECK(corner.occlusion > 0.2f);
    CHECK(corner.occlusion < 0.8f);
    const AcousticPath open = traceAcousticPath(
        scene,
        {.source = {3.0f, 0.0f, -6.0f}, .listener = Vec3(0.0f), .radius = 0.5f}
    );
    CHECK(open.occlusion == 1.0f);
    const AcousticPath closed = traceAcousticPath(
        scene,
        {.source = {-3.0f, 0.0f, -6.0f}, .listener = Vec3(0.0f), .radius = 0.5f}
    );
    CHECK(closed.occlusion == 0.0f);
    CHECK(closed.transmission[2] < closed.transmission[0]);
}

TEST_CASE_FIXTURE(WallFixture, "Audio walls: the ray budget is never exceeded, and every sound gets its turn")
{
    wall(AcousticPreset::Stone);
    const Ref<AudioClipAsset> sound = clip(3.0f, kLowTone);
    std::vector<AudioSource*> sources;
    for (int i = 0; i < 60; ++i) {
        AudioSource& each = source(
            "Sound " + std::to_string(i),
            {static_cast<float>(i % 10) - 5.0f, 0.0f, -6.0f},
            sound
        );
        each.setSpatialSound(undamped());
        each.setLoop(true);
        each.play();
        sources.push_back(&each);
    }
    AudioWorld& world = *scene.system<AudioWorld>();
    const int budget = AudioSettings{}.acousticRaysPerFrame();
    for (int frame = 0; frame < 10; ++frame) {
        tick();
        CHECK(world.raysLastFrame() <= budget);
        CHECK(world.raysLastFrame() > 0);
    }
    // За десять кадров каждый звук за стеной хоть раз посчитан: закрыт.
    for (const AudioSource* each : sources) {
        CHECK(world.pathOf(each->voice()).occlusion < 1.0f);
    }
}
