#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AcousticProbeData.hpp>
#include <yqlora/audio/AcousticProbes.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/editor/EditorSession.hpp>
#include <yqlora/editor/ProbeBaking.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneSerializer.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/scripting/GameModule.hpp>

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

using namespace yqlora;
using namespace yqlora::editor;

namespace fs = std::filesystem;

namespace {

constexpr float kRoom = 8.0f;
constexpr float kWall = 0.5f;
// Запекание маленькой комнаты - доли секунды; дольше - зависло.
constexpr auto kBakeLimit = std::chrono::seconds(60);
constexpr auto kPoll = std::chrono::milliseconds(10);

// Открытый проект с закрытой комнатой вокруг начала координат в сцене.
struct Fixture {
    Fixture()
    {
        std::string error;
        const auto created = createProject(test::freshDirectory("reverb_baking"), "Game", serializer, error);
        REQUIRE(created);
        directory = created->directory();
        REQUIRE(session.open(*Project::open(directory, registry)));
        REQUIRE_FALSE(session.scenePath().empty());
        Node& root = *session.scene().root();
        const float half = kRoom * 0.5f;
        const Vec3 axes[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
        int index = 0;
        for (const Vec3& axis : axes) {
            for (const float side : {-1.0f, 1.0f}) {
                auto& wall = root.addChild<Node3D>("Wall " + std::to_string(index++));
                wall.transform().setPosition(axis * side * (half + kWall * 0.5f));
                wall.addComponent<BoxCollider>().setSize(Vec3(kRoom + 2.0f * kWall) - axis * (kRoom + kWall));
            }
        }
        probes = &root.addChild<Node3D>("Probes").addComponent<AcousticProbes>();
        probes->size = Vec3(kRoom);
    }

    // Запечь и дождаться конца, как кадры редактора.
    void bake()
    {
        ProbeBaking& baking = session.probeBaking();
        REQUIRE(baking.start(*probes));
        CHECK(baking.bakes(*probes));
        const auto deadline = std::chrono::steady_clock::now() + kBakeLimit;
        while (baking.running() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(kPoll);
            baking.update();
        }
        REQUIRE_FALSE(baking.running());
    }

    test::EngineRegistry registry;
    SceneSerializer serializer{registry};
    Input input;
    EngineServices services{input, registry};
    GameModule gameModule{registry};
    EditorSession session{services, serializer, gameModule};
    fs::path directory;
    AcousticProbes* probes = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Probe baking: the editor writes the probes next to the scene and sets them")
{
    bake();
    const ResourceId baked = probes->data.id;
    REQUIRE(baked != 0);
    const auto file = session.project()->resources().path(baked);
    REQUIRE(file);
    CHECK(file->extension() == kAcousticProbesFileExtension);
    CHECK(file->parent_path() == session.scenePath().parent_path());
    CHECK(fs::exists(directory / *file));
    const auto* data = session.resources().find<AcousticProbeData>(baked);
    REQUIRE(data);
    CHECK(data->probeCount > 0);

    // Одна правка: отмена снимает ссылку, файл остаётся.
    REQUIRE(session.undo());
    CHECK(probes->data.id == 0);
    REQUIRE(session.redo());
    CHECK(probes->data.id == baked);

    // Новое запекание пишет в тот же файл.
    bake();
    CHECK(probes->data.id == baked);
}

TEST_CASE_FIXTURE(Fixture, "Probe baking: a cancelled bake writes nothing")
{
    ProbeBaking& baking = session.probeBaking();
    REQUIRE(baking.start(*probes));
    CHECK_FALSE(baking.start(*probes));
    baking.cancel();
    const auto deadline = std::chrono::steady_clock::now() + kBakeLimit;
    while (baking.running() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(kPoll);
        baking.update();
    }
    REQUIRE_FALSE(baking.running());
    CHECK(probes->data.id == 0);
}
