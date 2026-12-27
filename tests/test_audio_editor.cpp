#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioBus.hpp>
#include <yqlora/audio/AudioClip.hpp>
#include <yqlora/audio/AudioClipLoader.hpp>
#include <yqlora/audio/AudioRuntime.hpp>
#include <yqlora/audio/Decibels.hpp>
#include <yqlora/audio/SpatialSound.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/AudioBusTree.hpp>
#include <yqlora/editor/AudioClipInspection.hpp>
#include <yqlora/editor/AudioGizmoLines.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/editor/ShapeGizmoLines.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/resource/ResourceLoader.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/ZoneShape.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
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

namespace {

// Дальше всего от начала осей узла уходят линии на этом расстоянии.
float reach(const DebugLines& lines)
{
    float result = 0.0f;
    for (const DebugVertex& vertex : lines.tested()) {
        result = std::max(result, glm::length(vertex.position));
    }

    return result;
}

} // namespace

TEST_CASE("Audio editor: the gizmo of a source reaches its maxDistance and draws a cone only when narrower")
{
    SpatialSound sound;
    sound.minDistance = 2.0f;
    sound.maxDistance = 12.0f;
    const DebugLines round = spatialSoundLines(sound);
    CHECK(reach(round) == doctest::Approx(12.0f));

    sound.coneInnerAngle = 60.0f;
    sound.coneOuterAngle = 120.0f;
    const DebugLines cone = spatialSoundLines(sound);
    CHECK(cone.tested().size() > round.tested().size());
    // Конус - вперёд, по -Z, на minDistance.
    const bool forward = std::ranges::any_of(cone.tested(), [](const DebugVertex& vertex) {
        return vertex.position.z < -1.0f && vertex.position.z > -2.0f - 1e-4f;
    });
    CHECK(forward);
}

TEST_CASE("Audio editor: the gizmo of a zone draws its shape and the blend edge in metres")
{
    const ZoneShape sphere{.type = ZoneShapeType::Sphere, .radius = 3.0f, .blendDistance = 2.0f};
    CHECK(reach(zoneShapeLines(sphere, Vec3(1.0f))) == doctest::Approx(5.0f));
    // Узел вдвое больше: в его осях край вдвое короче, в мире - те же 2 м.
    CHECK(reach(zoneShapeLines(sphere, Vec3(2.0f))) == doctest::Approx(4.0f));
    // Край бледнее формы.
    const DebugLines lines = zoneShapeLines(sphere, Vec3(1.0f));
    for (const DebugVertex& vertex : lines.tested()) {
        const bool edge = glm::length(vertex.position) > 3.0f + 1e-3f;
        CHECK(vertex.color.a == doctest::Approx(edge ? kZoneBlendEdgeAlpha : 1.0f));
    }

    const ZoneShape box{.type = ZoneShapeType::Box, .size = Vec3(4.0f), .blendDistance = 0.0f};
    CHECK(reach(zoneShapeLines(box, Vec3(1.0f))) == doctest::Approx(std::sqrt(12.0f)));
    CHECK(zoneShapeLines({.type = ZoneShapeType::Global}, Vec3(1.0f)).empty());
}

TEST_CASE("Audio editor: decibels and volume convert both ways, silence at the bottom")
{
    CHECK(volumeToDecibels(1.0f) == doctest::Approx(0.0f));
    CHECK(volumeToDecibels(0.5f) == doctest::Approx(-6.0206f));
    CHECK(volumeToDecibels(0.0f) == kMinDecibels);
    CHECK(decibelsToVolume(-20.0f) == doctest::Approx(0.1f));
    CHECK(decibelsToVolume(kMinDecibels) == 0.0f);
    CHECK(decibelsToVolume(volumeToDecibels(0.37f)) == doctest::Approx(0.37f));
}

TEST_CASE("Audio editor: the tree of the default buses")
{
    const std::vector<AudioBus> buses = defaultAudioBuses();
    const std::vector<BusRow> rows = audioBusTree(buses);
    REQUIRE(rows.size() == buses.size());
    CHECK(rows[0] == BusRow{0, 0});
    for (std::size_t i = 1; i < rows.size(); ++i) {
        CHECK(rows[i] == BusRow{i, 1});
    }

    // Шина под Music и шина с замкнутыми родителями - как их соединит движок.
    std::vector<AudioBus> more = buses;
    const auto bus = [](std::string name, std::string parent) {
        AudioBus result;
        result.name = std::move(name);
        result.parent = std::move(parent);

        return result;
    };
    more.push_back(bus("Ambience", std::string(kMusicBus)));
    more.push_back(bus("A", "B"));
    more.push_back(bus("B", "A"));
    const std::vector<BusRow> tree = audioBusTree(more);
    REQUIRE(tree.size() == more.size());
    const auto rowOf = [&](std::string_view name) {
        return *std::ranges::find_if(tree, [&](const BusRow& row) {
            return more[row.index].name == name;
        });
    };
    CHECK(rowOf("Ambience").depth == 2);
    // Ambience сразу за Music.
    const auto music = std::ranges::find_if(tree, [&](const BusRow& row) {
        return more[row.index].name == kMusicBus;
    });
    CHECK(more[(music + 1)->index].name == "Ambience");
    CHECK(rowOf("A").depth == 1);
    CHECK(rowOf("B").depth == 1);
    CHECK(newAudioBusName(more) == "Bus");
}

TEST_CASE("Audio editor: a change of a bus volume is one edit of the settings file")
{
    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    std::string error;
    const auto created = createProject(test::freshDirectory("audio_bus_tree"), "Game", serializer, error);
    REQUIRE(created);
    REQUIRE(session.open(*Project::open(created->directory(), registry)));

    const std::vector<AudioBus> before = projectAudioBuses(session);
    REQUIRE(before.size() > 1);
    AudioBus music = before[1];
    music.volume = decibelsToVolume(-12.0f);
    REQUIRE(setAudioBus(session, 1, music));
    session.finishEdit();
    CHECK(projectAudioBuses(session)[1].volume == doctest::Approx(music.volume));
    CHECK(session.modified());

    REQUIRE(session.undo());
    CHECK(projectAudioBuses(session) == before);
    CHECK_FALSE(session.canUndo());
    // Тот же список - не правка.
    CHECK_FALSE(setAudioBuses(session, before));
}
