#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/audio/AudioBus.hpp>
#include <yqlora/audio/AudioChoice.hpp>
#include <yqlora/core/Display.hpp>
#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputBindings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/render/GraphicsChoice.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/SceneRequests.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/CheckBox.hpp>
#include <yqlora/ui/Dropdown.hpp>
#include <yqlora/ui/Label.hpp>
#include <yqlora/ui/MenuActions.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/SettingsMenu.hpp>
#include <yqlora/ui/Slider.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiScreen.hpp>
#include <yqlora/ui/UiScreens.hpp>

#include <algorithm>

using namespace yqlora;

namespace {

constexpr float kFrame = 0.1f;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        canvas = &scene.createRoot<UiCanvas>();
        screens = &canvas->addComponent<UiScreens>();
    }

    // Кадр игры: ввод, затем сцена.
    template <typename Press>
    void frame(Press&& press)
    {
        feeder.beginFrame();
        press();
        // Как вход кадра приложения: переназначение ловит клавишу до действий.
        services.inputBindings().update(feeder);
        feeder.updateActions(services.inputBindings().actions());
        scene.advance(kFrame);
    }

    void frame()
    {
        frame([] {
        });
    }

    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
    UiScreens* screens = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "MenuActions: buttons open and close screens, the pause action opens its menu, quit ends")
{
    auto& pause = canvas->addChild<Panel>("Pause");
    pause.addComponent<UiScreen>();
    pause.setActive(false);
    auto& opener = canvas->addComponent<MenuActions>();
    opener.screenNode = {pause.id()};
    opener.openOnAction = "Pause";
    auto& resume = pause.addChild<Button>("Resume");
    auto& resumeAction = resume.addComponent<MenuActions>();
    frame();

    frame([&] {
        feeder.keyDown(Key::Escape);
    });
    CHECK(screens->size() == 1);
    CHECK(pause.active());
    // Открытое меню по тому же действию не открывается второй раз.
    frame([&] {
        feeder.keyUp(Key::Escape);
    });
    CHECK(screens->size() == 1);

    resumeAction.closeScreen();
    CHECK(screens->size() == 0);
    CHECK_FALSE(pause.active());

    resumeAction.openScreen();
    CHECK(screens->size() == 0);
    opener.openScreen();
    opener.closeAllScreens();
    CHECK(screens->size() == 0);

    SceneRequests* requests = scene.system<SceneRequests>();
    REQUIRE(requests);
    CHECK_FALSE(requests->quitRequested());
    resumeAction.quitGame();
    CHECK(requests->quitRequested());

    resumeAction.targetScene = {42};
    resumeAction.loadScene();
    CHECK(requests->pending());
}

TEST_CASE_FIXTURE(Fixture, "SettingsMenu: controls show the choices of the player and change them at once")
{
    auto& page = canvas->addChild<VBox>("Settings");
    auto& windowMode = page.addChild<Dropdown>("WindowMode");
    auto& shadows = page.addChild<CheckBox>("Shadows");
    auto& quality = page.addChild<Dropdown>("Quality");
    auto& scale = page.addChild<Slider>("RenderScale");
    auto& rows = page.addChild<VBox>("Bindings");
    auto& status = page.addChild<Label>("Status");
    auto& menu = page.addComponent<SettingsMenu>();
    menu.windowMode = {windowMode.id()};
    menu.shadows = {shadows.id()};
    menu.shadowQuality = {quality.id()};
    menu.renderScale = {scale.id()};
    menu.bindings = {rows.id()};
    menu.status = {status.id()};
    services.graphics().setRenderScale(0.75f);
    frame();

    CHECK(windowMode.items().size() == 3);
    CHECK(windowMode.selected() == static_cast<int>(WindowMode::Windowed));
    CHECK(shadows.toggled());
    CHECK(quality.selected() == static_cast<int>(ShadowQuality::High));
    CHECK(scale.value() == doctest::Approx(0.75f));
    // Показ значений - не выбор игрока.
    CHECK_FALSE(services.display().chosenWindowMode());

    windowMode.onSelected.emit(static_cast<int>(WindowMode::Borderless));
    CHECK(services.display().chosenWindowMode() == WindowMode::Borderless);
    shadows.press();
    CHECK(services.graphics().chosenShadows() == false);
    quality.onSelected.emit(static_cast<int>(ShadowQuality::Low));
    CHECK(services.graphics().shadowQuality() == ShadowQuality::Low);
    scale.setValue(0.5f);
    CHECK(services.graphics().chosenRenderScale() == doctest::Approx(0.5f));

    // Строка на каждое действие, кроме действий интерфейса; кнопка привязки
    // ждёт новую клавишу.
    const auto jump = std::ranges::find(rows.children(), std::string("Jump"), [](const auto& child) {
        return child->name();
    });
    REQUIRE(jump != rows.children().end());
    CHECK(std::ranges::none_of(rows.children(), [](const auto& child) {
        return child->name() == "UiAccept";
    }));
    auto* binding = dynamic_cast<Button*>((*jump)->findChild("Binding 0"));
    REQUIRE(binding);
    CHECK(binding->text() == "Space");
    binding->press();
    CHECK(services.inputBindings().waiting());
    frame([&] {
        feeder.keyDown(Key::E);
    });
    // E занята Interact: отказ виден в строке состояния.
    CHECK(services.inputBindings().result().status == RebindStatus::Refused);
    CHECK(status.text() == "settings.takenBy");
    binding->press();
    frame([&] {
        feeder.keyUp(Key::E);
        feeder.keyDown(Key::J);
    });
    CHECK(binding->text() == "J");

    menu.resetAll();
    CHECK_FALSE(services.display().chosenWindowMode());
    CHECK_FALSE(services.graphics().chosenShadows());
    CHECK(binding->text() == "Space");
    CHECK(shadows.toggled());
}

TEST_CASE_FIXTURE(Fixture, "SettingsMenu: a volume row per bus shows and sets the volume the player chose")
{
    auto& page = canvas->addChild<VBox>("Settings");
    auto& rows = page.addChild<VBox>("Volumes");
    auto& menu = page.addComponent<SettingsMenu>();
    menu.volumes = {rows.id()};
    services.audioChoice().setVolume(kMusicBus, 0.4f);
    frame();

    // Без списка шин - все шины раздела Audio, по порядку.
    REQUIRE(rows.children().size() == defaultAudioBuses().size());
    CHECK(rows.children()[0]->name() == kMasterBus);
    const auto sliderOf = [&](std::string_view bus) {
        const auto row = std::ranges::find(rows.children(), std::string(bus), [](const auto& child) {
            return child->name();
        });
        REQUIRE(row != rows.children().end());
        auto* slider = dynamic_cast<Slider*>((*row)->findChild("Volume"));
        REQUIRE(slider);

        return slider;
    };
    CHECK(sliderOf(kMusicBus)->value() == doctest::Approx(0.4f));
    CHECK(sliderOf(kEffectsBus)->value() == doctest::Approx(1.0f));
    // Показ значения - не выбор игрока.
    CHECK_FALSE(services.audioChoice().chosenVolume(kEffectsBus));
    sliderOf(kEffectsBus)->setValue(0.25f);
    CHECK(services.audioChoice().chosenVolume(kEffectsBus) == doctest::Approx(0.25f));

    menu.resetAll();
    CHECK(services.audioChoice().chosenVolumes().empty());
    CHECK(sliderOf(kMusicBus)->value() == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "SettingsMenu: volumeBuses picks which buses get a row")
{
    auto& page = canvas->addChild<VBox>("Settings");
    auto& rows = page.addChild<VBox>("Volumes");
    auto& menu = page.addComponent<SettingsMenu>();
    menu.volumes = {rows.id()};
    menu.volumeBuses = {std::string(kMusicBus), std::string(kEffectsBus)};
    frame();
    REQUIRE(rows.children().size() == 2);
    CHECK(rows.children()[0]->name() == kMusicBus);
    CHECK(rows.children()[1]->name() == kEffectsBus);
}

TEST_CASE_FIXTURE(Fixture, "SettingsMenu: the headphones box chooses HRTF or speakers")
{
    auto& page = canvas->addChild<VBox>("Settings");
    auto& box = page.addChild<CheckBox>("Headphones");
    auto& menu = page.addComponent<SettingsMenu>();
    menu.headphones = {box.id()};
    frame();
    // По умолчанию - как в проекте: HRTF.
    CHECK(box.toggled());
    CHECK_FALSE(services.audioChoice().chosenHeadphones());
    box.press();
    CHECK(services.audioChoice().chosenHeadphones() == false);
}
