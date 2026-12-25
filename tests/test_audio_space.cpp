#include "AudioFixture.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/Acoustics.hpp>
#include <yqlora/audio/AudioChoice.hpp>
#include <yqlora/audio/AudioRuntime.hpp>

#include <cmath>
#include <string>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Высокий тон: и высоту источника HRTF, и воздух сильнее всего меняют на
// высоких частотах.
constexpr float kHighTone = 6000.0f;
constexpr float kLowTone = 150.0f;
// Громкость без затухания по расстоянию: так слышна только работа воздуха
// и HRTF, а не закон расстояния.
SpatialSound undamped()
{
    SpatialSound sound;
    sound.rolloff = AudioRolloff::Custom;
    sound.rolloffCurve = constantCurve(1.0f);

    return sound;
}

} // namespace

TEST_CASE_FIXTURE(
    AudioFixture,
    "Audio space: Steam Audio starts with its HRTF, the air takes more of the highs farther away"
)
{
    const Acoustics& acoustics = services.audio().acoustics();
    REQUIRE(acoustics.ready());
    const AcousticBands near = acoustics.airAbsorption(1.0f);
    const AcousticBands far = acoustics.airAbsorption(1000.0f);
    CHECK(near[2] > 0.95f);
    CHECK(far[2] < near[2]);
    CHECK(far[2] < far[0]);
}

TEST_CASE_FIXTURE(AudioFixture, "Audio space: a source above differs from one below with HRTF and not with panning")
{
    const auto heardFrom = [&](const Vec3& position) {
        AudioSource& sound = source("Sound", position, clip(1.0f, kHighTone));
        sound.setSpatialSound(undamped());
        sound.setLoop(true);
        sound.play();
        tick();
        const Loudness loudness = run(0.2f);
        scene.destroy(*sound.owner());
        tick();

        return loudness;
    };
    const Loudness aboveHrtf = heardFrom({0.0f, 3.0f, 0.0f});
    const Loudness belowHrtf = heardFrom({0.0f, -3.0f, 0.0f});
    CHECK(std::abs(aboveHrtf.total() - belowHrtf.total()) > aboveHrtf.total() * 0.05f);

    services.audioChoice().setHeadphones(false);
    const Loudness abovePanned = heardFrom({0.0f, 3.0f, 0.0f});
    const Loudness belowPanned = heardFrom({0.0f, -3.0f, 0.0f});
    CHECK(abovePanned.total() > kSilence);
    CHECK(abovePanned.total() == doctest::Approx(belowPanned.total()).epsilon(0.01));
}

TEST_CASE_FIXTURE(
    AudioFixture,
    "Audio space: the high band of a far source is quieter than of a near one at the same loudness"
)
{
    const auto heardAt = [&](float distance, float hertz, bool air) {
        AudioSource& sound = source("Sound", {0.0f, 0.0f, -distance}, clip(1.0f, hertz));
        SpatialSound spatial = undamped();
        spatial.airAbsorption = air;
        sound.setSpatialSound(spatial);
        sound.setLoop(true);
        sound.play();
        tick();
        const float total = run(0.2f).total();
        scene.destroy(*sound.owner());
        tick();

        return total;
    };
    const float highNear = heardAt(5.0f, kHighTone, true);
    const float highFar = heardAt(800.0f, kHighTone, true);
    CHECK(highFar < highNear * 0.7f);
    // Низкие воздух гасит куда слабее, а без поглощения дальний звучит как ближний.
    const float lowKept = heardAt(800.0f, kLowTone, true) / heardAt(5.0f, kLowTone, true);
    CHECK(lowKept > highFar / highNear + 0.1f);
    CHECK(heardAt(800.0f, kHighTone, false) == doctest::Approx(highNear).epsilon(0.05));
}

TEST_CASE_FIXTURE(AudioFixture, "Audio space: with the delay on, a source 343 m away starts one second late")
{
    AudioSource& thunder = source("Thunder", {0.0f, 0.0f, -kSpeedOfSound}, clip(2.0f));
    SpatialSound spatial = undamped();
    spatial.speedOfSoundDelay = true;
    spatial.airAbsorption = false;
    thunder.setSpatialSound(spatial);
    thunder.play();
    std::size_t silentFrames = 0;
    for (int i = 0; i < 90; ++i) {
        const Loudness heard = tick();
        if (heard.soundingFrames > 0) {
            silentFrames += kFramesPerTick - heard.soundingFrames;
            break;
        }
        silentFrames += kFramesPerTick;
    }
    // Секунда и один кадр Steam Audio, с запасом на кадр игры.
    CHECK(static_cast<float>(silentFrames) == doctest::Approx(static_cast<float>(kAudioSampleRate)).epsilon(0.03));
}
