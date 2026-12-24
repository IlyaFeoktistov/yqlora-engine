#include "EngineRegistry.hpp"
#include "RecordingDevice.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/JsonFile.hpp>
#include <yqlora/core/PlayerChoices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/render/FrameBuilder.hpp>
#include <yqlora/render/FrameExtract.hpp>
#include <yqlora/render/FrameFormats.hpp>
#include <yqlora/render/GraphicsChoice.hpp>
#include <yqlora/render/GraphicsSettings.hpp>
#include <yqlora/render/Renderer.hpp>
#include <yqlora/render/ViewPass.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>
#include <string>

using namespace yqlora;
using test::CommandKind;
using test::RecordingDevice;

namespace {

constexpr float kHalf = 0.5f;

bool drewWith(const RecordingDevice& device, std::string_view shader)
{
    return std::ranges::any_of(device.recorded, [&](const test::Command& command) {
        return command.kind == CommandKind::BindPipeline && command.shader == shader;
    });
}

// Кадр с одним видом и масштабом scale на тестовом устройстве.
void renderScaled(Renderer& renderer, float scale, std::vector<ViewPass*> passes = {})
{
    FrameData frame;
    frame.views.push_back({.camera = {}, .passes = std::move(passes)});
    frame.renderScale = scale;
    renderer.render(frame);
}

// Проход владельца вида, который ничего не рисует.
struct EmptyPass final : ViewPass {
    void addTo(RenderGraph& /*graph*/, const ViewPassInput& /*input*/) override
    {
    }
};

} // namespace

TEST_CASE("Player choices: display and graphics go to the file and back, other keys stay")
{
    const auto file = test::freshDirectory("player_choices") / std::string(kUserSettingsFile);
    test::writeFile(file, R"({"language": "ru"})");

    test::EngineRegistry registry;
    Input input;
    EngineServices services(input, registry);
    services.display().setResolution({1600, 900});
    services.display().setWindowMode(WindowMode::Borderless);
    services.graphics().setShadows(false);
    services.graphics().setShadowQuality(ShadowQuality::Low);
    services.graphics().setRenderScale(0.75f);
    services.graphics().setSharpness(0.3f);
    REQUIRE(writePlayerChoices(services, file));

    EngineServices again(input, registry);
    readPlayerChoices(again, file);
    CHECK(again.display().chosenResolution() == Resolution{1600, 900});
    CHECK(again.display().chosenWindowMode() == WindowMode::Borderless);
    CHECK_FALSE(again.display().chosenVsync());
    CHECK(again.graphics().chosenShadows() == false);
    CHECK(again.graphics().chosenShadowQuality() == ShadowQuality::Low);
    CHECK(again.graphics().chosenRenderScale() == doctest::Approx(0.75f));
    CHECK(again.graphics().chosenSharpness() == doctest::Approx(0.3f));
    // Язык пишет Language в тот же файл: запись выбора его не трогает.
    CHECK(readJsonFile(file)->at("language") == "ru");
    // Прочитанное - не выбор заново: ревизия у прочитавшего своя, но
    // повторная запись даёт тот же файл.
    REQUIRE(writePlayerChoices(again, file));
    EngineServices third(input, registry);
    readPlayerChoices(third, file);
    CHECK(third.graphics().chosenRenderScale() == doctest::Approx(0.75f));
}

TEST_CASE("Player choices: a wrong value is not chosen, an out of range one is clamped")
{
    GraphicsChoice graphics;
    readGraphicsChoice(
        graphics,
        nlohmann::json{{"shadows", 1}, {"shadowQuality", "Huge"}, {"renderScale", "big"}, {"sharpness", nullptr}}
    );
    CHECK_FALSE(graphics.chosenShadows());
    CHECK_FALSE(graphics.chosenShadowQuality());
    CHECK_FALSE(graphics.chosenRenderScale());
    CHECK_FALSE(graphics.chosenSharpness());

    readGraphicsChoice(graphics, nlohmann::json{{"renderScale", 0.1}, {"sharpness", 7}});
    CHECK(graphics.chosenRenderScale() == doctest::Approx(kMinRenderScale));
    CHECK(graphics.chosenSharpness() == doctest::Approx(1.0f));

    Display display;
    readDisplayChoice(display, nlohmann::json::array());
    CHECK_FALSE(display.chosenResolution());
}

TEST_CASE("Graphics choice: over the project, reset returns to it, every change raises the revision")
{
    GraphicsSettings project;
    project.renderScale = 0.8f;
    GraphicsChoice choice;
    CHECK(choice.shadows(project));
    CHECK(choice.shadowQuality() == ShadowQuality::High);
    CHECK(choice.renderScale(project) == doctest::Approx(0.8f));

    const std::uint64_t before = choice.revision();
    choice.setShadows(false);
    choice.setRenderScale(2.0f);
    CHECK_FALSE(choice.shadows(project));
    CHECK(choice.renderScale(project) == doctest::Approx(kMaxRenderScale));
    CHECK(choice.revision() == before + 2);

    choice.reset();
    CHECK(choice.shadows(project));
    CHECK(choice.renderScale(project) == doctest::Approx(0.8f));
}

TEST_CASE("Shadows: the player turns them off, the quality scales the maps and samples of the project")
{
    GraphicsSettings project;
    GraphicsChoice choice;
    const ShadowSettings high = shadowSettings(project, choice);
    CHECK(high.cascadeSize == project.shadowCascadeSize);
    CHECK(high.filterSamples == project.shadowFilterSamples);

    choice.setShadowQuality(ShadowQuality::Low);
    const ShadowSettings low = shadowSettings(project, choice);
    CHECK(low.cascadeSize < high.cascadeSize);
    CHECK(low.atlasSize < high.atlasSize);
    CHECK(low.filterSamples < high.filterSamples);
    CHECK(low.cascades < high.cascades);

    choice.setShadowQuality(ShadowQuality::Ultra);
    const ShadowSettings ultra = shadowSettings(project, choice);
    CHECK(ultra.cascadeSize > high.cascadeSize);
    CHECK(ultra.cascades == high.cascades);

    choice.setShadows(false);
    CHECK_FALSE(shadowSettings(project, choice).enabled);
}

TEST_CASE("Extract: the frame takes the shadows, the render scale and the sharpness chosen by the player")
{
    test::EngineRegistry registry;
    Input input;
    EngineServices services(input, registry);
    services.graphics().setShadows(false);
    services.graphics().setRenderScale(kHalf);
    services.graphics().setSharpness(0.25f);
    Scene scene(services);
    const FrameData frame = extractFrame(scene, 1.0f);
    CHECK_FALSE(frame.shadows.enabled);
    CHECK(frame.renderScale == doctest::Approx(kHalf));
    CHECK(frame.sharpness == doctest::Approx(0.25f));
}

TEST_CASE("Render scale: below 1 the scene is drawn smaller and FSR 1 brings it to the window")
{
    auto owned = std::make_unique<RecordingDevice>();
    RecordingDevice& device = *owned;
    Renderer renderer(GraphicsApi::OpenGL, std::move(owned), nullptr);
    // Постоянные текстуры рендерера (таблицы освещения) - не цели кадра.
    device.createdTextures.clear();
    const auto hdrSides = [&] {
        std::vector<int> sides;
        for (const rhi::TextureDesc& desc : device.createdTextures) {
            if (desc.format == kHdrColorFormat && !desc.cube) {
                sides.push_back(desc.width);
            }
        }

        return sides;
    };

    renderScaled(renderer, kHalf);
    CHECK(std::ranges::count(hdrSides(), RecordingDevice::kBackBufferSize / 2) == 1);
    CHECK(drewWith(device, "upscale/easu.frag"));
    CHECK(drewWith(device, "upscale/rcas.frag"));

    // Проходам владельца вида нужна глубина окна: такой кадр - в полном размере.
    device.createdTextures.clear();
    device.recorded.clear();
    EmptyPass pass;
    renderScaled(renderer, kHalf, {&pass});
    CHECK(std::ranges::count(hdrSides(), RecordingDevice::kBackBufferSize / 2) == 0);
    CHECK_FALSE(drewWith(device, "upscale/easu.frag"));
}
