#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>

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
};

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
