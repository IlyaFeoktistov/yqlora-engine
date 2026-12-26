#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/input/InputContexts.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <string>
#include <vector>

using namespace yqlora;

namespace {

// Элемент, который забирает щелчки, принимает фокус и текст и помнит, что получил.
class Probe final : public Control {
public:
    explicit Probe(std::string name = "Probe")
        : Control(std::move(name))
    {
        setPointerFilter(PointerFilter::Stop);
        setFocusable(true);
    }

    YQLORA_TYPE(Probe, Control)

    int downs = 0;
    int ups = 0;
    bool lastInside = false;
    std::vector<UiAction> actions;
    std::string text;
    std::vector<Key> keys;
    bool takesText = false;
    bool takesClicks = true;

protected:
    bool onPointerDown(MouseButton /*button*/, const Vec2& /*position*/) override
    {
        ++downs;

        return takesClicks;
    }

    void onPointerUp(MouseButton /*button*/, const Vec2& /*position*/, bool inside) override
    {
        ++ups;
        lastInside = inside;
    }

    bool onUiAction(UiAction action) override
    {
        actions.push_back(action);

        return action == UiAction::Accept;
    }

    bool wantsText() const override
    {
        return takesText;
    }

    void onText(std::string_view typed) override
    {
        text += typed;
    }

    void onKey(Key key) override
    {
        keys.push_back(key);
    }
};

struct Fixture {
    Fixture()
    {
        registry.registerNode<Probe>();
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(400.0f, 300.0f));
    }

    template <typename T = Probe>
    T& add(Node& parent, const Rect& rect)
    {
        auto& control = parent.addChild<T>();
        control.rectTransform().setOffsetMin(rect.position);
        control.rectTransform().setOffsetMax(rect.max());

        return control;
    }

    // Кадр: события до этого вызова - в feed, указатель - в pointer.
    void frame(std::optional<Vec2> pointer = std::nullopt)
    {
        feeder.updateActions(settings);
        ui().handleInput(feeder, settings, pointer);
    }

    void click(const Vec2& at)
    {
        feeder.beginFrame();
        feeder.mouseButtonDown(MouseButton::Left);
        frame(at);
        feeder.beginFrame();
        feeder.mouseButtonUp(MouseButton::Left);
        frame(at);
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
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "UI input: a click on a control over the game does not reach the action Fire")
{
    Probe& button = add(*canvas, {Vec2(10.0f), Vec2(100.0f, 40.0f)});

    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(50.0f, 30.0f));

    CHECK(button.downs == 1);
    CHECK(button.pressed());
    CHECK_FALSE(input.wasActionPressed("Fire"));
    CHECK_FALSE(input.isMouseButtonDown(MouseButton::Left));
    CHECK(input.consumedByUi());

    // Отпущена уже вне кнопки: всё равно её, и игра её не видит.
    feeder.beginFrame();
    feeder.mouseButtonUp(MouseButton::Left);
    frame(Vec2(300.0f, 200.0f));
    CHECK(button.ups == 1);
    CHECK_FALSE(button.lastInside);
    CHECK_FALSE(button.pressed());
    CHECK_FALSE(input.wasActionReleased("Fire"));

    // Мимо интерфейса щелчок - игры.
    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(300.0f, 200.0f));
    CHECK(input.wasActionPressed("Fire"));
    CHECK_FALSE(input.consumedByUi());
}

TEST_CASE_FIXTURE(Fixture, "UI input: a panel stops the click even if nobody takes it, a label lets it through")
{
    add<Panel>(*canvas, {Vec2(0.0f), Vec2(100.0f)});
    Probe& through = add(*canvas, {Vec2(200.0f, 0.0f), Vec2(100.0f)});
    through.setPointerFilter(PointerFilter::Ignore);

    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(50.0f));
    CHECK_FALSE(input.wasActionPressed("Fire"));
    // Пока кнопка зажата, она не появляется у игры.
    feeder.beginFrame();
    frame(Vec2(50.0f));
    CHECK_FALSE(input.isActionDown("Fire"));
    feeder.beginFrame();
    feeder.mouseButtonUp(MouseButton::Left);
    frame(Vec2(50.0f));

    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    frame(Vec2(250.0f, 50.0f));
    CHECK(through.downs == 0);
    CHECK(input.wasActionPressed("Fire"));
}

TEST_CASE_FIXTURE(Fixture, "UI input: with the cursor locked the interface under it takes no clicks and no wheel")
{
    add<Panel>(*canvas, {Vec2(0.0f), Vec2(100.0f)});
    // Игра держит курсор (обзор мышью): невидимый, он стоит над панелью.
    scene.setPlaying(true);
    auto& context = scene.root()->addChild<Node>("Look").addComponent<InputContext>();
    context.setCursor(CursorMode::Locked);
    // Компоненты включаются в начале кадра сцены.
    scene.advance(1.0f / 60.0f);
    services.inputContexts().apply(input, services.cursor(), settings);
    REQUIRE(services.cursor().mode() == CursorMode::Locked);

    feeder.beginFrame();
    feeder.mouseButtonDown(MouseButton::Left);
    feeder.wheelScrolled(1.0f);
    frame(Vec2(50.0f));
    CHECK(input.wasActionPressed("Fire"));
    CHECK(input.wheelDelta() == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI input: the canvas with the higher order gets the click first")
{
    Probe& below = add(*canvas, {Vec2(0.0f), Vec2(100.0f)});
    auto& top = canvas->addChild<UiCanvas>("Top");
    top.setScaleMode(CanvasScale::ConstantPixelSize);
    top.setOrder(1);
    Probe& above = add(top, {Vec2(50.0f), Vec2(100.0f)});

    click(Vec2(75.0f));
    CHECK(above.downs == 1);
    CHECK(below.downs == 0);
    CHECK(ui().focused() == &above);

    // Где верхнего нет - нижний.
    click(Vec2(25.0f));
    CHECK(below.downs == 1);
    CHECK(ui().controlAt(Vec2(25.0f)) == &below);
}

TEST_CASE_FIXTURE(Fixture, "UI input: a rotated control is hit where it is drawn")
{
    Probe& bar = add(*canvas, {Vec2(100.0f, 140.0f), Vec2(200.0f, 20.0f)});
    bar.rectTransform().setRotationDegrees(90.0f);
    scene.system<UiSystem>()->layout();

    // Повёрнутая на 90 градусов вокруг середины полоса стоит вертикально.
    CHECK(ui().controlAt(Vec2(200.0f, 70.0f)) == &bar);
    CHECK(ui().controlAt(Vec2(120.0f, 150.0f)) == nullptr);
}

TEST_CASE_FIXTURE(Fixture, "UI input: arrows move the focus to the neighbour by geometry, Accept goes to the focused")
{
    // Сетка 2 x 2, правая колонка чуть ниже.
    Probe& topLeft = add(*canvas, {Vec2(0.0f, 0.0f), Vec2(80.0f, 30.0f)});
    Probe& topRight = add(*canvas, {Vec2(200.0f, 10.0f), Vec2(80.0f, 30.0f)});
    Probe& bottomLeft = add(*canvas, {Vec2(0.0f, 100.0f), Vec2(80.0f, 30.0f)});
    Probe& bottomRight = add(*canvas, {Vec2(200.0f, 110.0f), Vec2(80.0f, 30.0f)});
    scene.system<UiSystem>()->layout();

    // Без фокуса стрелки - игры.
    feeder.beginFrame();
    feeder.keyDown(Key::Down);
    frame();
    CHECK(input.actionValue("MoveY") != 0.0f);
    feeder.beginFrame();
    feeder.keyUp(Key::Down);
    frame();

    REQUIRE(topLeft.grabFocus());
    press(Key::Right);
    CHECK(ui().focused() == &topRight);
    press(Key::Down);
    CHECK(ui().focused() == &bottomRight);
    press(Key::Left);
    CHECK(ui().focused() == &bottomLeft);
    // Дальше вниз никого: фокус остаётся.
    press(Key::Down);
    CHECK(ui().focused() == &bottomLeft);
    CHECK(bottomLeft.focused());
    CHECK_FALSE(topLeft.focused());

    // Сосед, заданный вручную, важнее геометрии.
    bottomLeft.setFocusNeighbour(FocusDirection::Right, {topRight.id()});
    press(Key::Right);
    CHECK(ui().focused() == &topRight);

    // С фокусом стрелки не водят игрока, а подтверждение получает элемент.
    feeder.beginFrame();
    feeder.keyDown(Key::Up);
    frame();
    CHECK(input.actionValue("MoveY") == 0.0f);
    feeder.beginFrame();
    feeder.keyUp(Key::Up);
    feeder.keyDown(Key::Enter);
    frame();
    CHECK(topRight.actions.back() == UiAction::Accept);
    CHECK(input.consumedByUi());
}

TEST_CASE_FIXTURE(Fixture, "UI input: text typed into a focused field, the keys do not reach the game")
{
    Probe& field = add(*canvas, {Vec2(0.0f), Vec2(200.0f, 30.0f)});
    field.takesText = true;
    click(Vec2(10.0f));
    REQUIRE(ui().focused() == &field);
    CHECK(ui().wantsTextInput());

    feeder.beginFrame();
    feeder.keyDown(Key::W);
    feeder.textEntered("wПри");
    feeder.textEntered("вет");
    frame();

    CHECK(field.text == "wПривет");
    CHECK(field.keys == std::vector<Key>{Key::W});
    CHECK(input.actionValue("MoveY") == 0.0f);
    CHECK(input.text().empty());

    // Щелчок мимо снимает фокус: клавиши снова игры.
    feeder.beginFrame();
    feeder.keyUp(Key::W);
    frame();
    click(Vec2(300.0f, 250.0f));
    CHECK(ui().focused() == nullptr);
    CHECK_FALSE(ui().wantsTextInput());
    feeder.beginFrame();
    feeder.keyDown(Key::W);
    frame();
    CHECK(input.actionValue("MoveY") == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "UI input: the pointer marks the hovered control, leaving it unmarks")
{
    Probe& button = add(*canvas, {Vec2(0.0f), Vec2(50.0f)});

    feeder.beginFrame();
    frame(Vec2(10.0f));
    CHECK(button.hovered());
    CHECK(ui().hovered() == &button);

    feeder.beginFrame();
    frame(Vec2(100.0f));
    CHECK_FALSE(button.hovered());

    feeder.beginFrame();
    frame(std::nullopt);
    CHECK(ui().hovered() == nullptr);
}
