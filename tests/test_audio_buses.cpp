#include "AudioFixture.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioBus.hpp>
#include <yqlora/audio/AudioChoice.hpp>
#include <yqlora/audio/AudioMixer.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioVoice.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/core/PlayerChoices.hpp>

#include <memory>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Высокий и низкий тон для фильтров, Гц.
constexpr float kHighTone = 8000.0f;
constexpr float kLowTone = 100.0f;
constexpr float kLowPassCutoff = 500.0f;

// Плоский звук: громкость не зависит от места.
SpatialSound flat()
{
    SpatialSound sound;
    sound.spatial = 0.0f;

    return sound;
}

struct BusFixture : AudioFixture {
    AudioWorld& world()
    {
        return *scene.system<AudioWorld>();
    }

    AudioSource& playing(const std::string& name, Ref<AudioClipAsset> sound, const std::string& bus)
    {
        AudioSource& result = source(name, Vec3(0.0f), sound);
        result.setSpatialSound(flat());
        result.setLoop(true);
        result.setBus(bus);
        result.play();

        return result;
    }
};

} // namespace

TEST_CASE("Audio buses: the defaults are Master with a limiter and four buses under it, Interface ignores the pause")
{
    const AudioSettings settings;
    REQUIRE(settings.bus(kMasterBus));
    CHECK(settings.bus(kMasterBus)->effects.size() == 1);
    CHECK(settings.bus(kMasterBus)->effects[0].type == AudioEffectType::Limiter);
    for (const std::string_view name : {kMusicBus, kEffectsBus, kVoiceBus, kInterfaceBus}) {
        CAPTURE(name);
        REQUIRE(settings.bus(name));
        CHECK(settings.bus(name)->parent == kMasterBus);
    }
    CHECK(settings.bus(kEffectsBus)->pausedWithGame);
    CHECK_FALSE(settings.bus(kInterfaceBus)->pausedWithGame);
}

TEST_CASE_FIXTURE(BusFixture, "Audio buses: a bus at 0.5 halves its sounds, muting Master silences all")
{
    playing("Music", clip(2.0f), std::string(kMusicBus));
    tick();
    const float full = run(0.2f).total();
    REQUIRE(full > kSilence);

    world().setBusVolume(kMusicBus, 0.5f);
    CHECK(world().busVolume(kMusicBus) == doctest::Approx(0.5f));
    tick();
    CHECK(run(0.2f).total() == doctest::Approx(full * 0.5f).epsilon(0.02));

    world().setBusMuted(kMasterBus, true);
    CHECK(world().busMuted(kMasterBus));
    tick();
    CHECK(run(0.2f).total() < kSilence);
}

TEST_CASE_FIXTURE(BusFixture, "Audio buses: a paused game stops Effects and not Interface")
{
    AudioSource& shot = playing("Shot", clip(2.0f), std::string(kEffectsBus));
    AudioSource& click = playing("Click", clip(2.0f), std::string(kInterfaceBus));
    run(0.2f);
    scene.time().setScale(0.0f);
    tick();
    const float shotTime = shot.time();
    const float clickTime = click.time();
    const float paused = run(0.25f).total();
    CHECK(paused > kSilence);
    CHECK(shot.time() == doctest::Approx(shotTime).epsilon(0.02));
    CHECK(click.time() > clickTime + 0.2f);

    // Только Interface звучит: тише, чем оба сразу.
    scene.time().setScale(1.0f);
    tick();
    CHECK(run(0.25f).total() > paused * 1.5f);
}

TEST_CASE_FIXTURE(BusFixture, "Audio buses: a low-pass cuts a high tone and lets a low one through")
{
    const auto heard = [&](float hertz) {
        AudioSource& tone = playing("Tone", clip(1.0f, hertz), std::string(kEffectsBus));
        tick();
        const float loudness = run(0.2f).total();
        scene.destroy(*tone.owner());
        tick();

        return loudness;
    };
    const float highBefore = heard(kHighTone);
    const float lowBefore = heard(kLowTone);

    AudioEffect lowPass;
    lowPass.type = AudioEffectType::LowPass;
    lowPass.cutoff = kLowPassCutoff;
    // Вместо лимитера Master - фильтр, до конца сцены.
    REQUIRE(world().setBusEffect(kMasterBus, 0, lowPass));
    CHECK(world().busEffect(kMasterBus, 0) == lowPass);
    CHECK_FALSE(world().setBusEffect(kMusicBus, 0, lowPass));
    CHECK(heard(kHighTone) < highBefore * 0.1f);
    CHECK(heard(kLowTone) > lowBefore * 0.8f);
}

TEST_CASE_FIXTURE(BusFixture, "Audio buses: the Master limiter keeps the sum under its ceiling")
{
    // Два громких звука: вместе 1.6, без лимитера отсчёт был бы выше 1.
    playing("First", clip(1.0f, 0.0f, 0.8f), std::string(kEffectsBus));
    playing("Second", clip(1.0f, 0.0f, 0.8f), std::string(kMusicBus));
    tick();
    const Loudness heard = run(0.2f);
    CHECK(heard.peak <= kDefaultCeiling + 1e-3f);
    CHECK(heard.peak > kDefaultCeiling * 0.9f);
}

TEST_CASE_FIXTURE(
    AudioFixture,
    "Audio buses: a bus whose parents go in a circle still reaches the output through Master"
)
{
    AudioBus first;
    first.name = "First";
    first.parent = "Second";
    AudioBus second;
    second.name = "Second";
    second.parent = "First";
    AudioMixer& mixer = services.audio().mixer();
    mixer.apply({first, second});
    REQUIRE(mixer.group("First"));
    CHECK(mixer.group("Missing") == mixer.group(kMasterBus));

    auto data = services.resources().share<AudioClipData>(clip(1.0f).id);
    AudioVoice voice(services.audio().engine(), data, mixer.group("First"), mixer.revision());
    REQUIRE(voice.valid());
    voice.play();
    std::vector<float> out(kFramesPerTick * kAudioChannels);
    services.audio().read(out);
    CHECK(std::ranges::any_of(out, [](float sample) {
        return std::abs(sample) > kSilence;
    }));
}

TEST_CASE("Audio buses: the player's volume survives a restart")
{
    const auto file = freshDirectory("audio_choice") / "settings.json";
    EngineRegistry registry;
    Input input;
    {
        EngineServices services(input, registry);
        services.audioChoice().setVolume(kMusicBus, 0.25f);
        services.audioChoice().setAcoustics(false);
        CHECK(services.audioChoice().chosenVolume(kEffectsBus) == std::nullopt);
        REQUIRE(writePlayerChoices(services, file));
    }
    EngineServices again(input, registry);
    readPlayerChoices(again, file);
    REQUIRE(again.audioChoice().chosenVolume(kMusicBus));
    CHECK(*again.audioChoice().chosenVolume(kMusicBus) == doctest::Approx(0.25f));
    CHECK_FALSE(again.audioChoice().acoustics());
}
