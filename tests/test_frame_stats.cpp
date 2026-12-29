#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/FrameLoop.hpp>
#include <yqlora/debug/FrameStats.hpp>
#include <yqlora/debug/StatsOverlay.hpp>
#include <yqlora/debug/StatsReport.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/render/FrameData.hpp>
#include <yqlora/render/Prepare.hpp>
#include <yqlora/render/PrimitiveMeshes.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <cstddef>

using namespace yqlora;
using namespace yqlora::test;

namespace {

constexpr double kFrameSeconds = 0.016;

// Стадии, которые ничего не делают: меряется только сам цикл.
struct IdleStages final : FrameStages {
    bool input() override
    {
        return true;
    }

    void simulate(float) override
    {
    }

    void updateTransforms() override
    {
    }

    void extract() override
    {
    }

    void render() override
    {
    }

    void interface() override
    {
    }

    void present() override
    {
    }
};

} // namespace

TEST_CASE("FrameStats: levels cycle, history keeps the last frames, nothing is kept while nobody looks")
{
    FrameStats stats;
    CHECK(stats.level() == StatsLevel::Off);
    stats.current().frameMs = 5.0f;
    stats.finishFrame();
    CHECK(stats.size() == 0);

    stats.cycleLevel();
    CHECK(stats.level() == StatsLevel::Short);
    for (std::size_t i = 0; i < kFrameStatsHistory + 10; ++i) {
        stats.current().frameMs = static_cast<float>(i);
        stats.finishFrame();
    }
    CHECK(stats.size() == kFrameStatsHistory);
    CHECK(stats.at(0).frameMs == static_cast<float>(kFrameStatsHistory + 9));
    CHECK(stats.at(kFrameStatsHistory - 1).frameMs == 10.0f);
    CHECK(stats.averageFrameMs(2) == doctest::Approx(static_cast<float>(kFrameStatsHistory) + 8.5f));

    // Замеры видеокарты приходят не каждый кадр: без новых остаются прошлые.
    stats.current().gpuPasses = {{.name = "scene", .milliseconds = 3.0f}};
    stats.current().gpuMs = 3.0f;
    stats.finishFrame();
    stats.finishFrame();
    REQUIRE(stats.at(0).gpuPasses.size() == 1);
    CHECK(stats.at(0).gpuMs == 3.0f);

    stats.cycleLevel();
    CHECK(stats.level() == StatsLevel::Full);
    stats.cycleLevel();
    CHECK(stats.level() == StatsLevel::Off);
    stats.finishFrame();
    CHECK(stats.size() == 0);
}

TEST_CASE("FrameLoop: the frame length and stage times go to the statistics only while they are watched")
{
    IdleStages stages;
    FrameStats stats;
    FrameLoop loop(stages, 0.1);
    loop.setStats(&stats);
    loop.reset(0.0);
    loop.runFrame(kFrameSeconds);
    CHECK(stats.size() == 0);

    stats.setLevel(StatsLevel::Full);
    loop.runFrame(2.0 * kFrameSeconds);
    loop.runFrame(3.0 * kFrameSeconds);
    REQUIRE(stats.size() == 2);
    CHECK(stats.at(0).frameMs == doctest::Approx(16.0f));
    for (const float milliseconds : stats.at(0).stageMs) {
        CHECK(milliseconds >= 0.0f);
    }
}

TEST_CASE("Draw counters: draw calls and triangles with instances, lines give no triangles")
{
    RecordingDevice device;
    auto shader = device.createShader({.name = "plain"});
    auto triangles = device.createPipeline({.shader = shader.get()});
    auto lines = device.createPipeline({.shader = shader.get(), .topology = rhi::Topology::Lines});
    rhi::CommandList& commands = device.commands();
    commands.transition(device.backBuffer(), rhi::ResourceState::ColorTarget);
    commands.beginRenderPass({.color = &device.backBuffer(), .depth = &device.backBufferDepth()});
    commands.bindPipeline(*triangles);
    commands.draw(36);
    commands.drawInstanced(36, 3);
    commands.bindPipeline(*lines);
    commands.draw(4);
    commands.endRenderPass();

    CHECK(commands.drawCounters() == rhi::DrawCounters{.drawCalls = 3, .triangles = 12 + 36});
    commands.resetDrawCounters();
    CHECK(commands.drawCounters() == rhi::DrawCounters{});
}

TEST_CASE("Prepare: an object out of the camera is counted as culled, a hidden layer is not counted")
{
    const MeshData cube = makeCube();
    const MaterialData opaque{};
    const std::vector<FrameMaterial> materials{{.data = &opaque}};
    std::vector<DrawItem> items;
    const auto add = [&](const Vec3& at, int layer = 0) {
        const Mat4 world = glm::translate(Mat4(1.0f), at);
        items.push_back({.mesh = &cube, .world = world, .bounds = transformBounds(cube.bounds, world), .layer = layer});
    };
    add(Vec3(-2.0f, 0.0f, 0.0f));
    add(Vec3(0.0f));
    add(Vec3(2.0f, 0.0f, 0.0f));
    // За камерой и в слое, которого вид не рисует.
    add(Vec3(0.0f, 0.0f, 20.0f));
    add(Vec3(0.0f), 1);
    const Vec3 eye(0.0f, 0.0f, 10.0f);
    const ViewData view{
        .camera =
            {
                .view = glm::lookAt(eye, Vec3(0.0f), Vec3(0.0f, 1.0f, 0.0f)),
                .projection = math::perspective(glm::radians(60.0f), 1.0f, 0.1f, 100.0f),
                .position = eye,
            },
        .mask = LayerMask{1},
    };
    const PreparedView prepared = prepareView(items, materials, view);
    CHECK(prepared.items.size() == 3);
    CHECK(prepared.culled == 1);
}

TEST_CASE("Statistics overlay: F3 cycles the levels, nothing is drawn while off, more when full")
{
    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    const InputSettings settings;
    EngineServices services{input, registry};
    Scene scene{services};
    scene.createRoot<UiCanvas>();
    scene.system<UiSystem>()->setScreenSize(Vec2(1280.0f, 720.0f));
    FrameStats& stats = services.stats();
    const auto press = [&] {
        feeder.beginFrame();
        feeder.keyDown(Key::F3);
        feeder.updateActions(settings);
    };
    const auto frame = [&] {
        FrameData data;
        extractStats(scene, data);
        stats.current().frameMs = 16.0f;
        stats.finishFrame();
        feeder.beginFrame();
        feeder.keyUp(Key::F3);
        feeder.updateActions(settings);

        return data.ui.vertices.size();
    };
    CHECK(frame() == 0);

    press();
    frame();
    CHECK(stats.level() == StatsLevel::Short);
    const std::size_t brief = frame();
    CHECK(brief > 0);

    press();
    frame();
    CHECK(stats.level() == StatsLevel::Full);
    CHECK(frame() > brief);
    CHECK(stats.at(0).nodes == 1);

    // В собранной игре без разрешения проекта F3 ничего не делает.
    stats.setToggleAllowed(false);
    press();
    frame();
    CHECK(stats.level() == StatsLevel::Full);
    stats.setToggleAllowed(true);
    press();
    frame();
    CHECK(stats.level() == StatsLevel::Off);
    CHECK(frame() == 0);
}

TEST_CASE("Stats report: averages of frames, percentiles, GPU passes and the most expensive zones")
{
    StatsReport report;
    for (int i = 0; i < 100; ++i) {
        FrameSample sample;
        sample.frameMs = i < 99 ? 10.0f : 50.0f;
        sample.stageMs[static_cast<std::size_t>(FrameStage::Render)] = 4.0f;
        sample.drawCalls = 200;
        sample.gpuPasses = {{.name = "shadow cascades", .milliseconds = 2.0f}};
        sample.gpuMs = 2.0f;
        const ProfileCapture capture{
            .frame = {.start = 0, .end = 10'000'000},
            .tracks = {{.thread = "Main", .events = {{.name = "Physics", .start = 0, .end = 3'000'000}}}},
        };
        report.addFrame(sample, capture);
    }
    const std::string text = report.text();
    CHECK(report.frames() == 100);
    CHECK(text.find("average 10.40") != std::string::npos);
    CHECK(text.find("median 10.00") != std::string::npos);
    CHECK(text.find("worst 50.00") != std::string::npos);
    CHECK(text.find("draw calls 200") != std::string::npos);
    CHECK(text.find("2.000  shadow cascades") != std::string::npos);
    CHECK(text.find("3.000") != std::string::npos);
    CHECK(text.find("Physics") != std::string::npos);
}
