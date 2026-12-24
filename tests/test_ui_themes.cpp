#include "EngineRegistry.hpp"
#include "LoadFile.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/resource/ResourceCache.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/Theme.hpp>
#include <yqlora/ui/ThemeFile.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiSystem.hpp>

using namespace yqlora;

namespace {

const Vec4 kRed{1.0f, 0.0f, 0.0f, 1.0f};
const Vec4 kGreen{0.0f, 1.0f, 0.0f, 1.0f};

ThemeData buttonTheme(const Vec4& color, float fontSize = 0.0f)
{
    ThemeData theme;
    theme.fontSize = fontSize;
    theme.styles.push_back({.part = "Button", .state = UiState::Normal, .style = {.color = color}});

    return theme;
}

struct Fixture {
    Fixture()
    {
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(400.0f, 300.0f));
    }

    Button& button(Node& parent)
    {
        auto& added = parent.addChild<Button>();
        added.setText("OK");
        added.rectTransform().setOffsetMax({100.0f, 40.0f});

        return added;
    }

    ResourceId addTheme(ThemeData theme)
    {
        return services.resources().addRuntime(std::move(theme));
    }

    test::EngineRegistry registry;
    Input input;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Themes: a hovered button takes the hovered style")
{
    Button& ok = button(*canvas);
    InputFeeder feeder(input);
    const InputSettings settings;
    CHECK(stateOf(ok) == UiState::Normal);

    feeder.beginFrame();
    feeder.updateActions(settings);
    scene.system<UiInputSystem>()->handleInput(feeder, settings, Vec2(10.0f));

    CHECK(stateOf(ok) == UiState::Hovered);
    const UiTheme& look = ok.theme();
    CHECK(look.style("Button", stateOf(ok)).color == defaultUiTheme().style("Button", UiState::Hovered).color);
    CHECK(look.style("Button", UiState::Hovered).color != look.style("Button", UiState::Normal).color);
}

TEST_CASE_FIXTURE(Fixture, "Themes: a child canvas inherits the theme, an override of a control wins over it")
{
    // Без тем - тема по умолчанию.
    CHECK(&button(*canvas).theme() == &defaultUiTheme());
    canvas->setTheme({addTheme(buttonTheme(kRed, 40.0f))});
    auto& child = canvas->addChild<UiCanvas>("Child");
    Button& inherited = button(child);
    Button& overridden = button(child);
    overridden.setThemeOverride({addTheme(buttonTheme(kGreen))});

    CHECK(inherited.theme().style("Button", UiState::Normal).color == kRed);
    CHECK(inherited.theme().fontSize == doctest::Approx(40.0f));
    CHECK(overridden.theme().style("Button", UiState::Normal).color == kGreen);
    // Что тема элемента не задала, берётся у темы выше и у темы по умолчанию.
    CHECK(overridden.theme().fontSize == doctest::Approx(40.0f));
    CHECK(
        overridden.theme().style("Button", UiState::Pressed).color
        == defaultUiTheme().style("Button", UiState::Pressed).color
    );
}

TEST_CASE_FIXTURE(Fixture, "Themes: a changed theme lays the interface out again")
{
    const ResourceId theme = addTheme(buttonTheme(kRed, 20.0f));
    canvas->setTheme({theme});
    Button& ok = button(*canvas);
    scene.updateTransforms();
    const float small = ok.minimumSize().y;

    REQUIRE(services.resources().updateRuntime(theme, buttonTheme(kRed, 60.0f)));
    scene.updateTransforms();

    CHECK(ok.minimumSize().y > small + 30.0f);
    CHECK(ok.theme().fontSize == doctest::Approx(60.0f));
}

TEST_CASE("Theme file: styles go to JSON and back, the loader reads them")
{
    ThemeData theme = buttonTheme(kRed, 30.0f);
    theme.styles.push_back({
        .part = "Slider.knob",
        .state = UiState::Focused,
        .style = {.color = kGreen, .cornerRadius = 4.0f, .borderWidth = 2.0f, .padding = Vec4(1.0f, 2.0f, 3.0f, 4.0f)},
    });
    const nlohmann::json json = themeToJson(theme);
    std::string error;
    const auto back = themeFromJson(json, error);
    REQUIRE(back);
    CHECK(back->fontSize == doctest::Approx(30.0f));
    REQUIRE(back->styles.size() == 2);
    CHECK(back->styles[1].part == "Slider.knob");
    CHECK(back->styles[1].state == UiState::Focused);
    CHECK(back->styles[1].style.padding == Vec4(1.0f, 2.0f, 3.0f, 4.0f));
    CHECK(back->styles[1].style.borderWidth == doctest::Approx(2.0f));

    const std::filesystem::path directory = test::freshDirectory("theme_file");
    REQUIRE(writeThemeFile(directory / "dark.ytheme", theme));
    const LoadResult loaded = test::loadFile(ThemeLoader{}, directory / "dark.ytheme");
    REQUIRE(loaded.error.empty());
    CHECK(static_cast<const ThemeData*>(loaded.resources[0].data.get())->styles.size() == 2);
    CHECK_FALSE(themeFromJson(nlohmann::json::array(), error));
}
