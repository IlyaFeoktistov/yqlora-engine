#include "AudioFixture.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioChoice.hpp>
#include <yqlora/audio/AudioSettings.hpp>
#include <yqlora/audio/AudioWorld.hpp>
#include <yqlora/editor/ProjectSetup.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/physics/PhysicsMaterialData.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/scene/SceneSerializer.hpp>

#include <optional>
#include <string>

using namespace yqlora;
using namespace yqlora::test;

namespace {

// Дом из двух комнат вдоль Z с общей каменной стеной на z = 0 и проёмом
// двери справа (x от kDoorLeft до kDoorRight). Слушатель в передней
// комнате смотрит на стену, звук - за стеной напротив него.
constexpr float kHalfWidth = 4.0f;
constexpr float kHalfLength = 8.0f;
constexpr float kHeight = 4.0f;
constexpr float kThickness = 0.5f;
constexpr float kDoorLeft = 2.0f;
constexpr float kDoorRight = 3.5f;
constexpr float kRoomDepth = 4.3f;
constexpr float kProbeSpacing = 1.0f;
// Тон, по которому HRTF различает стороны.
constexpr float kTone = 2000.0f;

struct HouseFixture : AudioFixture {
    HouseFixture()
    {
        const SceneSerializer serializer(registry);
        std::string error;
        project = editor::createProject(freshDirectory("audio paths"), "Game", serializer, error);
        REQUIRE(project);
        services.setProject(&*project);
        // Без отзвука: слышно только прямой звук и обход.
        settings().setReflections(false);

        PhysicsMaterialData stone;
        stone.acoustic = AcousticPreset::Stone;
        material = Ref<PhysicsMaterialData>{services.resources().addRuntime(stone)};
        const float wallX = kHalfWidth + kThickness * 0.5f;
        const float wallZ = kHalfLength + kThickness * 0.5f;
        const float middle = kHeight * 0.5f;
        const float width = 2.0f * kHalfWidth + 2.0f * kThickness;
        block("Floor", {0.0f, -kThickness * 0.5f, 0.0f}, {width, kThickness, 2.0f * wallZ});
        block("Ceiling", {0.0f, kHeight + kThickness * 0.5f, 0.0f}, {width, kThickness, 2.0f * wallZ});
        block("West", {-wallX, middle, 0.0f}, {kThickness, kHeight, 2.0f * kHalfLength});
        block("East", {wallX, middle, 0.0f}, {kThickness, kHeight, 2.0f * kHalfLength});
        block("North", {0.0f, middle, -wallZ}, {width, kHeight, kThickness});
        block("South", {0.0f, middle, wallZ}, {width, kHeight, kThickness});
        const float leftPart = kDoorLeft + kHalfWidth;
        block("Wall", {-kHalfWidth + leftPart * 0.5f, middle, 0.0f}, {leftPart, kHeight, kThickness});
        const float rightPart = kHalfWidth - kDoorRight;
        block("Wall right", {kDoorRight + rightPart * 0.5f, middle, 0.0f}, {rightPart, kHeight, kThickness});
        door = &block(
            "Door",
            {(kDoorLeft + kDoorRight) * 0.5f, middle, 0.0f},
            {kDoorRight - kDoorLeft, kHeight, kThickness}
        );
        door->setEnabled(false);

        const float ears = kDefaultProbeHeight;
        ear->transform().setPosition({0.3f, ears, kRoomDepth});
        bakedProbes({0.0f, middle, 0.0f}, {2.0f * kHalfWidth, kHeight, 2.0f * kHalfLength}, kProbeSpacing);
        voice = &source("Voice", {0.3f, ears, -kRoomDepth}, clip(1.0f, kTone));
        voice->setLoop(true);
    }

    ~HouseFixture()
    {
        services.setProject(nullptr);
    }

    HouseFixture(const HouseFixture&) = delete;
    HouseFixture& operator=(const HouseFixture&) = delete;

    AudioSettings& settings()
    {
        return project->settings().get<AudioSettings>();
    }

    BoxCollider& block(const std::string& name, const Vec3& center, const Vec3& size)
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(center);
        auto& box = node.addComponent<BoxCollider>();
        box.setSize(size);
        box.setMaterial(material);

        return box;
    }

    // Звук, когда пути посчитаны и сглаживание улеглось.
    Loudness listen()
    {
        if (!voice->isPlaying()) {
            voice->play();
        }
        run(0.1f);
        scene.system<AudioWorld>()->simulateReflectionsNow();
        run(0.5f);

        return run(0.5f);
    }

    std::optional<Project> project;
    Ref<PhysicsMaterialData> material;
    BoxCollider* door = nullptr;
    AudioSource* voice = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(HouseFixture, "Audio paths: a sound behind a wall is heard from the direction of the door")
{
    const Loudness around = listen();
    CHECK(around.right > around.left * 3.0f);

    HouseFixture direct;
    direct.settings().setPathing(false);
    const Loudness wall = direct.listen();
    CHECK(around.total() > wall.total() * 2.0f);
}

TEST_CASE_FIXTURE(HouseFixture, "Audio paths: closing the door muffles the sound")
{
    const Loudness open = listen();
    door->setEnabled(true);
    const Loudness closed = listen();
    CHECK(closed.total() < open.total() * 0.4f);

    // Закрыто - слышно только сквозь стену, как без обхода.
    HouseFixture direct;
    direct.settings().setPathing(false);
    CHECK(closed.total() == doctest::Approx(direct.listen().total()).epsilon(0.1));
}

TEST_CASE_FIXTURE(HouseFixture, "Audio paths: with pathing off only the wall muffles the sound")
{
    settings().setPathing(false);
    const Loudness wall = listen();
    // Только сквозь стену, прямо спереди: направления двери нет.
    CHECK(wall.right < wall.left * 2.0f);
    CHECK(wall.total() > 0.0f);
}

TEST_CASE_FIXTURE(HouseFixture, "Audio paths: the player turns off the sound of places")
{
    services.audioChoice().setAcoustics(false);
    const Loudness chosen = listen();

    HouseFixture direct;
    direct.settings().setPathing(false);
    CHECK(chosen.total() == doctest::Approx(direct.listen().total()).epsilon(0.1));
}
