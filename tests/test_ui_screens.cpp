#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Cursor.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/input/InputContexts.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Timer.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/Dialog.hpp>
#include <yqlora/ui/Dropdown.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/Tabs.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiScreen.hpp>
#include <yqlora/ui/UiScreens.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <vector>

using namespace yqlora;

namespace {

constexpr float kFrame = 0.1f;

struct Fixture {
    Fixture()
    {
        scene.setPlaying(true);
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(400.0f, 300.0f));
        screens = &canvas->addComponent<UiScreens>();
        openButton = &button(*canvas, {Vec2(0.0f), Vec2(100.0f, 40.0f)});
    }

    Button& button(Node& parent, const Rect& rect)
    {
        auto& added = parent.addChild<Button>();
        added.rectTransform().setOffsetMin(rect.position);
        added.rectTransform().setOffsetMax(rect.max());

        return added;
    }

    // Экран под холстом, выключенный до открытия.
    Panel& screen(const Rect& rect)
    {
        auto& panel = canvas->addChild<Panel>("Screen");
        panel.rectTransform().setOffsetMin(rect.position);
        panel.rectTransform().setOffsetMax(rect.max());
        panel.setActive(false);

        return panel;
    }

    void frame(std::optional<Vec2> pointer = std::nullopt)
    {
        feeder.updateActions(settings);
        scene.system<UiInputSystem>()->handleInput(feeder, settings, pointer);
    }

    void press(Key key)
    {
        feeder.beginFrame();
        feeder.keyDown(key);
        frame();
        feeder.beginFrame();
        feeder.keyUp(key);
        frame();
    }

    UiInputSystem& ui()
    {
        return *scene.system<UiInputSystem>();
    }

    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    InputSettings settings;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
    UiScreens* screens = nullptr;
    Button* openButton = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI screens: UiCancel closes the top screen, the focus returns to the button that opened it")
{
    Panel& options = screen({Vec2(50.0f), Vec2(200.0f)});
    Button& back = button(options, {Vec2(60.0f), Vec2(80.0f, 30.0f)});
    REQUIRE(openButton->grabFocus());

    screens->push(options);
    CHECK(options.active());
    CHECK(screens->size() == 1);
    CHECK(ui().focused() == &back);
    CHECK(options.getComponent<UiScreen>()->open());

    // Escape - и UiCancel, и Pause: экран закрылся, а Pause игра не увидела.
    feeder.beginFrame();
    feeder.keyDown(Key::Escape);
    frame();
    CHECK(screens->size() == 0);
    CHECK_FALSE(options.active());
    CHECK(ui().focused() == openButton);
    CHECK_FALSE(input.wasActionPressed("Pause"));

    // Без экранов отмена ничего не закрывает и не забирает.
    feeder.beginFrame();
    feeder.keyUp(Key::Escape);
    frame();
    feeder.beginFrame();
    feeder.keyDown(Key::Escape);
    frame();
    CHECK(input.wasActionPressed("Pause"));
}

TEST_CASE_FIXTURE(Fixture, "UI screens: a pausing screen stops game time and game timers, not unscaled ones")
{
    auto& game = canvas->addComponent<Timer>();
    game.duration = 1.0f;
    auto& menu = canvas->addChild<Node>("Clock").addComponent<Timer>();
    menu.duration = 1.0f;
    menu.unscaled = true;
    scene.advance(kFrame);
    game.start();
    menu.start();

    Panel& pause = screen({Vec2(0.0f), Vec2(100.0f)});
    pause.addComponent<UiScreen>().setPausesGame(true);
    screens->push(pause);
    for (int i = 0; i < 5; ++i) {
        scene.advance(kFrame);
    }

    CHECK(scene.time().scale() == 0.0f);
    CHECK(game.remaining() == doctest::Approx(1.0f));
    CHECK(menu.remaining() == doctest::Approx(0.5f));

    screens->pop();
    CHECK(scene.time().scale() == doctest::Approx(1.0f));
    scene.advance(kFrame);
    CHECK(game.remaining() < 1.0f);
}

TEST_CASE_FIXTURE(Fixture, "UI screens: a modal screen takes the pointer and keeps the focus inside")
{
    Panel& dialog = screen({Vec2(200.0f, 100.0f), Vec2(150.0f)});
    dialog.addComponent<UiScreen>().setModal(true);
    Button& yes = button(dialog, {Vec2(10.0f), Vec2(60.0f, 30.0f)});
    Button& no = button(dialog, {Vec2(80.0f, 10.0f), Vec2(60.0f, 30.0f)});
    int opened = 0;
    openButton->onPressed
        .connect(
            *screens,
            [&] {
                ++opened;
            }
        )
        .release();
    screens->push(dialog);
    REQUIRE(ui().focused() == &yes);

    // Щелчок по кнопке под модальным экраном не доходит ни до неё, ни до игры.
    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(20.0f));
    feeder.beginFrame();
    feeder.mouseButtonUp(MouseButton::Left);
    frame(Vec2(20.0f));
    CHECK(opened == 0);
    CHECK_FALSE(input.wasActionPressed("Fire"));
    CHECK(ui().focused() == &yes);

    // Влево от "Да" никого в экране нет: кнопка под ним не в счёт.
    press(Key::Left);
    CHECK(ui().focused() == &yes);
    press(Key::Right);
    CHECK(ui().focused() == &no);
}

TEST_CASE_FIXTURE(Fixture, "UI screens: a screen that needs the cursor shows it while open")
{
    // Игрок захватил курсор.
    canvas->addChild<Node>("Player").addComponent<InputContext>();
    scene.advance(kFrame);
    feeder.updateActions(settings);
    services.inputContexts().apply(input, services.cursor(), settings);
    CHECK(services.cursor().mode() == CursorMode::Locked);

    Panel& menu = screen({Vec2(0.0f), Vec2(100.0f)});
    screens->push(menu);
    scene.advance(kFrame);
    feeder.updateActions(settings);
    services.inputContexts().apply(input, services.cursor(), settings);
    CHECK(services.cursor().mode() == CursorMode::Visible);
    CHECK(input.isActionMuted("MoveX"));

    screens->pop();
    scene.advance(kFrame);
    feeder.updateActions(settings);
    services.inputContexts().apply(input, services.cursor(), settings);
    CHECK(services.cursor().mode() == CursorMode::Locked);
}

TEST_CASE_FIXTURE(Fixture, "Dropdown: opens over everything, a click on an item chooses it, a click outside closes")
{
    auto& quality = canvas->addChild<Dropdown>();
    quality.rectTransform().setOffsetMin({200.0f, 0.0f});
    quality.rectTransform().setOffsetMax({350.0f, 40.0f});
    quality.setItems({"Low", "Medium", "High"});
    quality.setSelected(1);
    std::vector<int> chosen;
    quality.onSelected
        .connect(
            *screens,
            [&](int index) {
                chosen.push_back(index);
            }
        )
        .release();
    scene.system<UiSystem>()->layout();

    const auto click = [&](const Vec2& at) {
        feeder.beginFrame();
        feeder.mouseButtonDown(MouseButton::Left);
        frame(at);
        feeder.beginFrame();
        feeder.mouseButtonUp(MouseButton::Left);
        frame(at);
    };
    click(Vec2(250.0f, 20.0f));
    REQUIRE(quality.isOpen());
    CHECK(ui().popup() == &quality);

    // Третий пункт: под полем, третья строка списка. Щелчок не уходит ни в игру,
    // ни к тому, что под списком.
    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    const float row = (quality.size().y + 1.0f) * 2.5f;
    frame(Vec2(250.0f, 40.0f + row));
    CHECK_FALSE(input.wasActionPressed("Fire"));
    CHECK(chosen == std::vector<int>{2});
    CHECK(quality.selectedItem() == "High");
    CHECK_FALSE(quality.isOpen());
    feeder.beginFrame();
    feeder.mouseButtonUp(MouseButton::Left);
    frame(Vec2(250.0f, 40.0f + row));

    // Мимо - закрывает без выбора.
    click(Vec2(250.0f, 20.0f));
    REQUIRE(quality.isOpen());
    click(Vec2(10.0f, 250.0f));
    CHECK_FALSE(quality.isOpen());
    CHECK(chosen.size() == 1);

    // Клавишами: раскрыть, вверх, выбрать.
    REQUIRE(quality.grabFocus());
    press(Key::Enter);
    REQUIRE(quality.isOpen());
    press(Key::Up);
    press(Key::Enter);
    CHECK(chosen.back() == 1);
}

TEST_CASE_FIXTURE(Fixture, "Tabs: one page is shown, a title click or the arrows switch it")
{
    auto& tabs = canvas->addChild<Tabs>();
    tabs.setAnchorPreset(AnchorPreset::Full);
    auto& video = tabs.addChild<Panel>("Video");
    auto& audio = tabs.addChild<Panel>("Audio");
    std::vector<int> changes;
    tabs.onTabChanged
        .connect(
            *screens,
            [&](int index) {
                changes.push_back(index);
            }
        )
        .release();
    scene.system<UiSystem>()->layout();

    CHECK(video.active());
    CHECK_FALSE(audio.active());
    CHECK(video.position().y > 0.0f);
    CHECK(video.size().x == doctest::Approx(400.0f));

    REQUIRE(tabs.grabFocus());
    press(Key::Right);
    CHECK(tabs.current() == 1);
    CHECK(audio.active());
    CHECK_FALSE(video.active());
    // Дальше вправо вкладок нет: фокус уходит соседу, вкладка та же.
    press(Key::Right);
    CHECK(tabs.current() == 1);

    // Заголовок первой вкладки - у левого края полосы.
    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(5.0f));
    CHECK(tabs.current() == 0);
    CHECK(changes == std::vector<int>{1, 0});
}

TEST_CASE_FIXTURE(Fixture, "Dialog: shown modal, a button closes it with its number, UiCancel with -1")
{
    auto& dialog = canvas->addChild<Dialog>();
    dialog.setTitle("Quit?");
    dialog.setText("Progress since the last checkpoint is lost.");
    dialog.setButtons({"Yes", "No"});
    dialog.setActive(false);
    std::vector<int> closed;
    dialog.onClosed
        .connect(
            *screens,
            [&](int index) {
                closed.push_back(index);
            }
        )
        .release();

    REQUIRE(openButton->grabFocus());
    REQUIRE(dialog.show());
    CHECK(dialog.active());
    CHECK(ui().focused() == &dialog);
    REQUIRE(screens->modalTop() == &dialog);

    press(Key::Right);
    press(Key::Enter);
    CHECK(closed == std::vector<int>{1});
    CHECK_FALSE(dialog.active());
    CHECK(ui().focused() == openButton);

    REQUIRE(dialog.show());
    press(Key::Escape);
    CHECK(closed.back() == -1);
    CHECK(screens->size() == 0);
}
