#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>
#include <vector>

using namespace yqlora;

namespace {

// Кадров за одно чтение: десятая доля секунды.
constexpr std::size_t kReadFrames = kAudioSampleRate / 10;

} // namespace

TEST_CASE("Audio: the runtime starts on first use, without a device it reads silence")
{
    AudioRuntime runtime;
    CHECK_FALSE(runtime.started());
    std::vector<float> frames(kReadFrames * kAudioChannels, 1.0f);
    runtime.read(frames);
    CHECK(runtime.started());
    CHECK(runtime.output() == AudioOutput::None);
    CHECK(std::ranges::all_of(frames, [](float sample) {
        return sample == 0.0f;
    }));
}

TEST_CASE("Audio: the mute chosen before the start holds after it")
{
    AudioRuntime runtime;
    runtime.setMuted(true);
    runtime.start();
    CHECK(runtime.muted());
    runtime.setMuted(false);
    CHECK_FALSE(runtime.muted());
}

TEST_CASE("Audio: one runtime is shared with the Play copy, a scene sounds only while playing")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services(input, registry);
    Input playInput;
    EngineServices play(playInput, services);
    CHECK(&play.audio() == &services.audio());

    Scene edited(services);
    edited.createRoot<Node3D>("Root");
    const AudioWorld* world = edited.system<AudioWorld>();
    REQUIRE(world);
    CHECK_FALSE(world->audible());
    edited.setPlaying(true);
    CHECK(world->audible());
}
