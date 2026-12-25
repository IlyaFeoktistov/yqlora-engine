#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioClip.hpp>
#include <yqlora/audio/AudioClipLoader.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/AudioClipInspection.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceLoader.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using namespace yqlora;
using namespace yqlora::editor;

namespace {

constexpr std::uint32_t kRate = 1000;
constexpr float kHigh = 0.5f;
constexpr float kLow = -0.25f;

// Моно, полсекунды kHigh, полсекунды kLow.
std::shared_ptr<AudioClipData> stepClip()
{
    auto clip = std::make_shared<AudioClipData>();
    clip->channels = 1;
    clip->sampleRate = kRate;
    clip->frames = kRate;
    clip->samples.assign(kRate / 2, kHigh);
    clip->samples.resize(kRate, kLow);

    return clip;
}

} // namespace

TEST_CASE("Audio editor: the waveform of a known clip")
{
    const auto clip = stepClip();
    const std::vector<WaveformColumn> two = audioWaveform(clip, 2);
    REQUIRE(two.size() == 2);
    CHECK(two[0] == WaveformColumn{kHigh, kHigh});
    CHECK(two[1] == WaveformColumn{kLow, kLow});

    // Столбец на стыке берёт обе половины.
    const std::vector<WaveformColumn> three = audioWaveform(clip, 3);
    REQUIRE(three.size() == 3);
    CHECK(three[1] == WaveformColumn{kLow, kHigh});

    CHECK(audioWaveform(nullptr, 2).empty());
    CHECK(audioWaveform(clip, 0).empty());
}

TEST_CASE("Audio editor: a streamed clip has the same waveform as a decompressed one")
{
    // Синусы 440 и 660 Гц с амплитудой 0.5, см. test_audio_clips.cpp.
    const auto file = std::filesystem::path(YQLORA_TEST_DATA_DIR) / "audio" / "tone.wav";
    std::ifstream in(file, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), {}};
    const AudioClipLoader loader;
    const auto load = [&](AudioLoadMode mode) {
        LoadRequest request{.file = file, .bytes = bytes, .import = toJson(AudioClipImport{.loadMode = mode})};
        LoadResult result = loader.load(request);
        REQUIRE(result.resources.size() == 1);

        return std::static_pointer_cast<const AudioClipData>(result.resources[0].data);
    };
    constexpr std::size_t kColumns = 10;
    const auto whole = audioWaveform(load(AudioLoadMode::Decompress), kColumns);
    const auto streamed = audioWaveform(load(AudioLoadMode::Stream), kColumns);
    REQUIRE(whole.size() == kColumns);
    CHECK(streamed == whole);
    for (const WaveformColumn& column : whole) {
        CHECK(column.high == doctest::Approx(0.5f).epsilon(0.05));
        CHECK(column.low == doctest::Approx(-0.5f).epsilon(0.05));
    }
}

TEST_CASE("Audio editor: the preview plays one clip at a time and stops")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    services.audio().start();
    const ResourceId first = services.resources().addRuntime(*stepClip());
    const ResourceId second = services.resources().addRuntime(*stepClip());

    AudioPreview& preview = session.audioPreview();
    REQUIRE(preview.play(first));
    CHECK(preview.playing(first));
    REQUIRE(preview.play(second));
    CHECK_FALSE(preview.playing(first));
    CHECK(preview.playing(second));
    preview.stop();
    CHECK_FALSE(preview.playing(second));
    CHECK_FALSE(preview.play(0));
}
