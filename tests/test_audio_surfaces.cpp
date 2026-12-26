#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/audio/FootstepSounds.hpp>
#include <yqlora/audio/ImpactSound.hpp>
#include <yqlora/audio/SurfaceSound.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/physics/PhysicsSettings.hpp>
#include <yqlora/physics/RigidBody.hpp>

#include <set>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Клипы длиннее теста: каждый сыгранный звук ещё звучит и виден в
// oneShotCount.
constexpr float kLongClip = 20.0f;
constexpr float kCrateMass = 10.0f;
constexpr float kLowDrop = 0.5f;
constexpr float kHighDrop = 4.0f;
constexpr int kStrides = 10;

struct SurfaceFixture : AudioFixture {
    ResourceId material(AcousticPreset preset)
    {
        PhysicsMaterialData data;
        data.acoustic = preset;

        return services.resources().addRuntime(data);
    }

    // Пол 20x20 м с верхом на y = 0.
    void floor(ResourceId surface = 0)
    {
        auto& node = scene.root()->addChild<Node3D>("Floor");
        node.transform().setPosition({0.0f, -0.1f, 0.0f});
        auto& box = node.addComponent<BoxCollider>();
        box.setSize({20.0f, 0.2f, 20.0f});
        box.setMaterial(Ref<PhysicsMaterialData>{surface});
    }

    ImpactSound& crate(const Vec3& position, Ref<AudioClipAsset> sound)
    {
        auto& node = scene.root()->addChild<Node3D>("Crate");
        node.transform().setPosition(position);
        node.addComponent<BoxCollider>().setSize(Vec3{0.5f});
        node.addComponent<RigidBody>().setMass(kCrateMass);
        auto& impact = node.addComponent<ImpactSound>();
        impact.setClips({sound});

        return impact;
    }

    FootstepSounds& walker(const Vec3& position, Ref<AudioClipAsset> sound)
    {
        auto& node = scene.root()->addChild<Node3D>("Walker");
        node.transform().setPosition(position);
        auto& steps = node.addComponent<FootstepSounds>();
        steps.setClips({sound});

        return steps;
    }

    // Узел шагов идёт вдоль X со скоростью speed, м/с, seconds секунд.
    void walk(FootstepSounds& steps, float speed, float seconds)
    {
        auto& node = static_cast<Node3D&>(*steps.owner());
        for (int i = 0; i < static_cast<int>(std::lround(seconds / kFrame)); ++i) {
            node.transform().setPosition(node.transform().position() + Vec3{speed * kFrame, 0.0f, 0.0f});
            tick();
        }
    }

    std::size_t oneShots()
    {
        return scene.system<AudioWorld>()->oneShotCount();
    }
};

} // namespace

TEST_CASE("Surface sounds: the material picks its clips, an unknown one the fallback")
{
    const PhysicsSettings settings;
    const ResourceId stone = 101;
    const ResourceId wood = 102;
    const std::vector<Ref<AudioClipAsset>> fallback{{1}};
    const std::vector<SurfaceSound> surfaces{
        {.material = {stone}, .clips = {{2}}},
        // Пустой материал - материал по умолчанию раздела Physics.
        {.material = {}, .clips = {{3}}},
    };

    CHECK(clipsForSurface(surfaces, fallback, stone, settings).front().id == 2);
    CHECK(clipsForSurface(surfaces, fallback, settings.materialFor({}), settings).front().id == 3);
    CHECK(clipsForSurface(surfaces, fallback, wood, settings).front().id == 1);
}

TEST_CASE("Surface sounds: a clip is never chosen twice in a row, and every clip comes up")
{
    ClipChooser chooser(7);
    const std::vector<Ref<AudioClipAsset>> clips{{1}, {2}, {3}};
    std::set<ResourceId> seen;
    ResourceId last = 0;
    for (int i = 0; i < 300; ++i) {
        const ResourceId id = chooser.pick(clips).id;
        CHECK(id != last);
        seen.insert(id);
        last = id;
    }
    CHECK(seen.size() == clips.size());
    CHECK(chooser.pick({}).id == 0);
    // Из одного клипа выбирать нечего: он и звучит.
    CHECK(chooser.pick({{5}}).id == 5);
    CHECK(chooser.pick({{5}}).id == 5);
}

TEST_CASE_FIXTURE(SurfaceFixture, "Impact sound: a dropped crate plays one sound, louder from higher, none at rest")
{
    floor();
    const Ref<AudioClipAsset> sound = clip(kLongClip);
    ImpactSound& low = crate({-3.0f, kLowDrop, 0.0f}, sound);
    ImpactSound& high = crate({3.0f, kHighDrop, 0.0f}, sound);
    run(2.0f);

    CHECK(oneShots() == 2);
    CHECK(low.lastClip().id == sound.id);
    CHECK(high.lastVolume() > low.lastVolume());
    // Лежат: новых звуков нет.
    run(1.0f);
    CHECK(oneShots() == 2);
}

TEST_CASE_FIXTURE(SurfaceFixture, "Impact sound: a hit below minImpulse is silent, play() sounds without a contact")
{
    floor();
    const Ref<AudioClipAsset> sound = clip(kLongClip);
    ImpactSound& impact = crate({0.0f, kLowDrop, 0.0f}, sound);
    impact.setMinImpulse(1000.0f);
    run(1.5f);
    CHECK(oneShots() == 0);
    CHECK(impact.lastClip().id == 0);

    CHECK_FALSE(impact.play(10.0f, {0.0f, 0.0f, 0.0f}));
    CHECK(impact.play(2000.0f, {0.0f, 0.0f, 0.0f}));
    CHECK(impact.lastVolume() == doctest::Approx(impact.volume()));
    CHECK(oneShots() == 1);
}

TEST_CASE_FIXTURE(SurfaceFixture, "Impact sound: the material of the floor picks its clips")
{
    const ResourceId stone = material(AcousticPreset::Stone);
    floor(stone);
    const Ref<AudioClipAsset> generic = clip(kLongClip);
    const Ref<AudioClipAsset> onStone = clip(kLongClip);
    ImpactSound& impact = crate({0.0f, kHighDrop, 0.0f}, generic);
    impact.setSurfaces({{.material = {stone}, .clips = {onStone}}});
    run(2.0f);

    CHECK(impact.lastClip().id == onStone.id);
}

TEST_CASE_FIXTURE(SurfaceFixture, "Footsteps: ten strides play ten steps, standing and flying none")
{
    floor();
    FootstepSounds& steps = walker({-8.0f, 0.0f, 0.0f}, clip(kLongClip));
    // Свой шаг, а не по умолчанию: десять шагов умещаются на полу.
    steps.setStride(1.0f);
    run(0.5f);
    CHECK(steps.grounded());
    CHECK(oneShots() == 0);

    // Чуть больше десяти шагов: последний не должен попасть на границу.
    walk(steps, 2.0f, (kStrides + 0.5f) * steps.stride() / 2.0f);
    CHECK(oneShots() == kStrides);

    auto& node = static_cast<Node3D&>(*steps.owner());
    node.transform().setPosition({0.0f, 5.0f, 0.0f});
    tick();
    CHECK_FALSE(steps.grounded());
    walk(steps, 2.0f, 2.0f);
    CHECK(oneShots() == kStrides);
}

TEST_CASE_FIXTURE(SurfaceFixture, "Footsteps: with feet a step sounds when a foot comes down, not by the distance")
{
    floor();
    FootstepSounds& steps = walker({-8.0f, 0.0f, 0.0f}, clip(kLongClip));
    auto& node = static_cast<Node3D&>(*steps.owner());
    // Стопы как у анимации шага: по очереди поднимаются на 10 см и опускаются.
    auto& left = node.addChild<Node3D>("Left");
    auto& right = node.addChild<Node3D>("Right");
    left.transform().setPosition({-0.1f, 0.1f, 0.0f});
    right.transform().setPosition({0.1f, 0.1f, 0.0f});
    steps.setFeet({NodeRef{left.id()}, NodeRef{right.id()}});
    run(0.5f);

    // Без движения стоп шагов нет, сколько бы узел ни прошёл.
    walk(steps, 2.0f, 2.0f);
    CHECK(oneShots() == 0);

    constexpr int kSteps = 4;
    for (int i = 0; i < kSteps; ++i) {
        Node3D& foot = i % 2 == 0 ? left : right;
        const float x = foot.transform().position().x;
        foot.transform().setPosition({x, 0.2f, 0.0f});
        walk(steps, 1.0f, 0.2f);
        CHECK(oneShots() == static_cast<std::size_t>(i));
        foot.transform().setPosition({x, 0.1f, 0.0f});
        tick();
        CHECK(oneShots() == static_cast<std::size_t>(i + 1));
    }
}

TEST_CASE_FIXTURE(SurfaceFixture, "Footsteps: a step on stone plays the stone clip, a landing plays one loud step")
{
    const ResourceId stone = material(AcousticPreset::Stone);
    floor(stone);
    const Ref<AudioClipAsset> onStone = clip(kLongClip);
    FootstepSounds& steps = walker({0.0f, 3.0f, 0.0f}, clip(kLongClip));
    steps.setSurfaces({{.material = {stone}, .clips = {onStone}}});
    steps.setLandingVolume(1.0f);
    steps.setVolume(0.5f);
    run(0.5f);
    CHECK(oneShots() == 0);

    // Приземлился после полусекунды в воздухе.
    static_cast<Node3D&>(*steps.owner()).transform().setPosition({0.0f, 0.0f, 0.0f});
    tick();
    CHECK(oneShots() == 1);
    CHECK(steps.lastVolume() == doctest::Approx(1.0f));
    CHECK(steps.lastClip().id == onStone.id);

    CHECK(steps.step());
    CHECK(steps.lastVolume() == doctest::Approx(0.5f));
    CHECK(oneShots() == 2);
}
