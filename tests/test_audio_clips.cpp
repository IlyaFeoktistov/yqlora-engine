#include "EngineRegistry.hpp"
#include "LoadFile.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioClip.hpp>
#include <yqlora/audio/AudioClipLoader.hpp>
#include <yqlora/audio/AudioClipReader.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/import/PackageEntry.hpp>
#include <yqlora/import/PackageWriter.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/Package.hpp>
#include <yqlora/resource/ResourceCache.hpp>

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace yqlora;
using namespace yqlora::test;
namespace fs = std::filesystem;

namespace {

// Образцы в tests/data/audio: стерео 22050 Гц, 0.2 секунды, слева синус
// 440 Гц, справа 660 Гц, амплитуда 0.5. Сделаны libsndfile 1.2.2 (пакет
// Python soundfile): WAV и FLAC 16 бит, Ogg Vorbis, MP3 LAME.
const fs::path kAudioDir = fs::path(YQLORA_TEST_DATA_DIR) / "audio";
constexpr std::uint32_t kSampleRate = 22050;
constexpr std::uint32_t kChannels = 2;
constexpr std::uint64_t kFrames = 4410;
constexpr float kAmplitude = 0.5f;
// MP3 кодируется кадрами по 1152 отсчёта: декодер отдаёт с запасом не
// больше двух кадров, если в файле нет сведений о задержке кодировщика.
constexpr std::uint64_t kMp3Slack = 2 * 1152;
// Сжатие с потерями меняет отсчёты, но не громкость: запас на амплитуду.
constexpr float kLossyPeakSlack = 0.1f;

std::shared_ptr<AudioClipData> loadClip(const fs::path& file, nlohmann::json import = nlohmann::json::object())
{
    const AudioClipLoader loader;
    LoadResult result = loadFile(loader, file, std::move(import));
    INFO(result.error);
    REQUIRE(result.resources.size() == 1);
    CHECK(result.resources[0].kind == AudioClipData::kResourceKind);

    return std::static_pointer_cast<AudioClipData>(result.resources[0].data);
}

// Все кадры клипа читателем, по куску за раз.
std::vector<float> readAll(const std::shared_ptr<const AudioClipData>& clip)
{
    AudioClipReader reader(clip);
    REQUIRE(reader.valid());
    std::vector<float> all;
    std::vector<float> chunk(1000 * clip->channels);
    while (const std::uint64_t read = reader.read(chunk)) {
        all.insert(all.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(read * clip->channels));
    }

    return all;
}

float peak(const std::vector<float>& samples)
{
    float result = 0.0f;
    for (const float sample : samples) {
        result = std::max(result, std::abs(sample));
    }

    return result;
}

} // namespace

TEST_CASE("Audio clips: each format decodes to the expected length, channels and rate")
{
    for (const char* name : {"tone.wav", "tone.flac", "tone.ogg", "tone.mp3"}) {
        CAPTURE(name);
        const auto clip = loadClip(kAudioDir / name);
        CHECK(clip->channels == kChannels);
        CHECK(clip->sampleRate == kSampleRate);
        if (fs::path(name).extension() == ".mp3") {
            CHECK(clip->frames >= kFrames);
            CHECK(clip->frames <= kFrames + kMp3Slack);
        } else {
            CHECK(clip->frames == kFrames);
        }
        CHECK(clip->samples.size() == clip->frames * kChannels);
        CHECK(clip->bytes.empty());
        CHECK(peak(clip->samples) == doctest::Approx(kAmplitude).epsilon(kLossyPeakSlack));
    }
}

TEST_CASE("Audio clips: forceMono gives one channel, the length stays")
{
    const auto clip = loadClip(kAudioDir / "tone.flac", toJson(AudioClipImport{.forceMono = true}));
    CHECK(clip->channels == 1);
    CHECK(clip->frames == kFrames);
    CHECK(clip->samples.size() == kFrames);
    CHECK(clip->import.forceMono);
}

TEST_CASE("Audio clips: a streamed clip and a decompressed one give the same samples")
{
    for (const char* name : {"tone.wav", "tone.ogg"}) {
        CAPTURE(name);
        const auto whole = loadClip(kAudioDir / name);
        const auto streamed = loadClip(kAudioDir / name, toJson(AudioClipImport{.loadMode = AudioLoadMode::Stream}));
        // Поток держит файл, а не кадры, и знает длину до игры.
        CHECK(streamed->samples.empty());
        CHECK_FALSE(streamed->bytes.empty());
        CHECK(streamed->frames == whole->frames);
        CHECK(streamed->seconds() == doctest::Approx(0.2));

        const std::vector<float> fromMemory = readAll(whole);
        const std::vector<float> decoded = readAll(streamed);
        CHECK(fromMemory == whole->samples);
        CHECK(decoded == fromMemory);

        // Переход к кадру - те же отсчёты с того места.
        const std::uint64_t middle = kFrames / 2;
        AudioClipReader reader(streamed);
        REQUIRE(reader.seek(middle));
        std::vector<float> frame(kChannels);
        CHECK(reader.read(frame) == 1);
        CHECK(frame[0] == whole->samples[middle * kChannels]);
        CHECK(frame[1] == whole->samples[middle * kChannels + 1]);
    }
}

TEST_CASE("Audio clips: a broken or empty file is a resource error, a reader of nothing reads nothing")
{
    const fs::path directory = freshDirectory("audio_clips_broken");
    writeFile(directory / "noise.wav", "RIFF this is not a sound at all");
    writeFile(directory / "empty.ogg", "");
    const AudioClipLoader loader;
    for (const char* name : {"noise.wav", "empty.ogg"}) {
        CAPTURE(name);
        const LoadResult result = loadFile(loader, directory / name);
        CHECK(result.resources.empty());
        CHECK_FALSE(result.error.empty());
    }

    AudioClipReader reader(nullptr);
    CHECK_FALSE(reader.valid());
    std::vector<float> out(kChannels);
    CHECK(reader.read(out) == 0);
    CHECK_FALSE(reader.seek(0));
}

TEST_CASE("Audio clips: import settings come back from JSON, unknown values fall back to defaults")
{
    const AudioClipImport streamed{.loadMode = AudioLoadMode::Stream, .forceMono = true};
    CHECK(audioClipImportFromJson(toJson(streamed)) == streamed);
    // Значения по умолчанию в .meta не пишутся.
    CHECK(toJson(AudioClipImport{}).empty());
    CHECK(audioClipImportFromJson(nlohmann::json{{"loadMode", "Somehow"}}) == AudioClipImport{});
    CHECK(audioClipImportFromJson(nlohmann::json::array()) == AudioClipImport{});
}

TEST_CASE("Audio clips: a clip goes into the package as its compressed file with its settings and loads from it")
{
    const fs::path directory = freshDirectory("audio_clips_package/Game");
    const fs::path packageFile = freshDirectory("audio_clips_package/build") / "game.ypak";
    EngineRegistry registry;
    Input input;
    REQUIRE(Project::create(directory, "Game", registry));
    auto project = Project::open(directory, registry);
    REQUIRE(project);
    fs::create_directories(directory / "sounds");
    fs::copy_file(kAudioDir / "tone.ogg", directory / "sounds" / "tone.ogg");
    const ResourceId id = project->resources().add("sounds/tone.ogg");
    REQUIRE(
        project->resources().setImportSettings(id, toJson(AudioClipImport{.loadMode = AudioLoadMode::Stream}).dump())
    );
    {
        EngineServices editor(input, registry);
        editor.setProject(&*project);
        REQUIRE(editor.resources().find<AudioClipData>(id));
        std::string error;
        auto entry = packageEntryOf(editor.resources(), *project, id, error);
        INFO(error);
        REQUIRE(entry);
        CHECK(entry->file.storage == PackageStorage::Source);
        CHECK(entry->bytes.size() == fs::file_size(kAudioDir / "tone.ogg"));
        PackageWriter writer(packageFile);
        REQUIRE(writer.add(std::move(entry->file), entry->bytes));
        REQUIRE(writer.finish(project->name(), project->settings().values()));
        editor.setProject(nullptr);
    }
    project.reset();
    fs::remove_all(directory);

    auto packaged = Project::openPackage(packageFile, registry);
    REQUIRE(packaged);
    EngineServices game(input, registry);
    game.setProject(&*packaged);
    const auto clip = game.resources().share<AudioClipData>(id);
    REQUIRE(clip);
    CHECK(clip->import.loadMode == AudioLoadMode::Stream);
    CHECK(clip->frames == kFrames);
    CHECK(readAll(clip).size() == kFrames * kChannels);
    game.setProject(nullptr);
}
