#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AmbientZone.hpp>
#include <yqlora/audio/AudioWorld.hpp>

#include <string>

using namespace yqlora;
using namespace yqlora::test;

namespace {

constexpr float kBedSeconds = 1.0f;
constexpr float kBedVolume = 0.8f;
// Дольше перехода громкости фона.
constexpr float kSettle = 1.0f;

struct AmbienceFixture : AudioFixture {
    AmbientZone& zone(const std::string& name, const Vec3& position, const ZoneShape& shape)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(position);
        auto& result = node.addComponent<AmbientZone>();
        result.shape = shape;
        result.clip = clip(kBedSeconds);
        result.volume = kBedVolume;

        return result;
    }

    float volumeOf(const AmbientZone& zone) const
    {
        return scene.system<AudioWorld>()->ambientVolume(zone);
    }

    // Слушатель переходит в position и стоит там, пока фон не устоится.
    Loudness standAt(const Vec3& position)
    {
        ear->transform().setPosition(position);
        run(kSettle);

        return tick();
    }
};

} // namespace

TEST_CASE_FIXTURE(AmbienceFixture, "Audio ambience: a zone fades in as the listener enters and out as it leaves")
{
    const Vec3 centre{10.0f, 0.0f, 0.0f};
    AmbientZone& stream = zone(
        "Stream",
        centre,
        {.type = ZoneShapeType::Sphere, .radius = 2.0f, .blendDistance = 4.0f}
    );

    CHECK(standAt(centre + Vec3(20.0f, 0.0f, 0.0f)).soundingFrames == 0);
    CHECK(volumeOf(stream) == 0.0f);

    // Вход - не скачком, а за доли секунды.
    ear->transform().setPosition(centre);
    tick();
    CHECK(volumeOf(stream) > 0.0f);
    CHECK(volumeOf(stream) < kBedVolume * 0.5f);
    const Loudness inside = standAt(centre);
    CHECK(volumeOf(stream) == doctest::Approx(kBedVolume));
    CHECK(inside.soundingFrames == kFramesPerTick);

    // На половине края - половина громкости.
    const Loudness edge = standAt(centre + Vec3(4.0f, 0.0f, 0.0f));
    CHECK(volumeOf(stream) == doctest::Approx(kBedVolume * 0.5f));
    CHECK(edge.total() == doctest::Approx(inside.total() * 0.5f).epsilon(0.05));

    CHECK(standAt(centre + Vec3(20.0f, 0.0f, 0.0f)).soundingFrames == 0);
    CHECK(volumeOf(stream) == 0.0f);
}

TEST_CASE_FIXTURE(AmbienceFixture, "Audio ambience: a zone of a higher priority covers a lower one")
{
    AmbientZone& forest = zone("Forest", {}, {.type = ZoneShapeType::Global});
    AmbientZone& house = zone("House", {}, {.type = ZoneShapeType::Box, .size = Vec3(4.0f), .blendDistance = 2.0f});
    house.priority = 1;

    standAt({});
    CHECK(volumeOf(house) == doctest::Approx(kBedVolume));
    CHECK(volumeOf(forest) == doctest::Approx(0.0f));

    // На пороге, на половине края дома: оба на половине.
    standAt({3.0f, 0.0f, 0.0f});
    CHECK(volumeOf(house) == doctest::Approx(kBedVolume * 0.5f));
    CHECK(volumeOf(forest) == doctest::Approx(kBedVolume * 0.5f));

    standAt({10.0f, 0.0f, 0.0f});
    CHECK(volumeOf(house) == doctest::Approx(0.0f));
    CHECK(volumeOf(forest) == doctest::Approx(kBedVolume));
}

TEST_CASE("Audio ambience: zones of one priority sound together and cover lower ones by the heaviest")
{
    const std::vector<float> shares = blendAmbientZones({{0, 1.0f}, {1, 0.5f}, {1, 0.25f}});
    CHECK(shares[1] == doctest::Approx(0.5f));
    CHECK(shares[2] == doctest::Approx(0.25f));
    CHECK(shares[0] == doctest::Approx(0.5f));
}
