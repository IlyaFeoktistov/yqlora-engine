#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/ui/BoxContainer.hpp>
#include <yqlora/ui/Button.hpp>
#include <yqlora/ui/CheckBox.hpp>
#include <yqlora/ui/LineEdit.hpp>
#include <yqlora/ui/Panel.hpp>
#include <yqlora/ui/ProgressBar.hpp>
#include <yqlora/ui/Scroll.hpp>
#include <yqlora/ui/Slider.hpp>
#include <yqlora/ui/UiCanvas.hpp>
#include <yqlora/ui/UiDrawList.hpp>
#include <yqlora/ui/UiDrawing.hpp>
#include <yqlora/ui/UiInputSystem.hpp>
#include <yqlora/ui/UiSystem.hpp>

#include <string>
#include <vector>

using namespace yqlora;

namespace {

// Подписчик событий из кода: компонент, чья жизнь держит подписку.
struct Listener final : Component {
    YQLORA_TYPE(Listener, Component)
};

struct Fixture {
    Fixture()
    {
        registry.registerComponent<Listener>();
        scene.setPlaying(true);
        canvas = &scene.createRoot<UiCanvas>();
        canvas->setScaleMode(CanvasScale::ConstantPixelSize);
        scene.system<UiSystem>()->setScreenSize(Vec2(400.0f, 300.0f));
        listener = &canvas->addComponent<Listener>();
    }

    template <typename T>
    T& add(Node& parent, const Rect& rect)
    {
        auto& control = parent.addChild<T>();
        control.rectTransform().setOffsetMin(rect.position);
        control.rectTransform().setOffsetMax(rect.max());

        return control;
    }

    void frame(std::optional<Vec2> pointer = std::nullopt)
    {
        feeder.updateActions(settings);
        scene.system<UiInputSystem>()->handleInput(feeder, settings, pointer);
    }

    void pointerDown(const Vec2& at)
    {
        feeder.beginFrame();
        feeder.mouseButtonDown(MouseButton::Left);
        frame(at);
    }

    void pointerUp(const Vec2& at)
    {
        feeder.beginFrame();
        feeder.mouseButtonUp(MouseButton::Left);
        frame(at);
    }

    void click(const Vec2& at)
    {
        pointerDown(at);
        pointerUp(at);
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

    void type(std::string_view text)
    {
        feeder.beginFrame();
        feeder.textEntered(text);
        frame();
    }

    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    InputSettings settings;
    EngineServices services{input, registry};
    Scene scene{services};
    UiCanvas* canvas = nullptr;
    Listener* listener = nullptr;
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Button: onPressed once per click and on UiAccept in focus")
{
    auto& button = add<Button>(*canvas, {Vec2(10.0f), Vec2(120.0f, 40.0f)});
    button.setText("Play");
    int pressed = 0;
    button.onPressed
        .connect(
            *listener,
            [&] {
                ++pressed;
            }
        )
        .release();

    click(Vec2(50.0f, 30.0f));
    CHECK(pressed == 1);
    CHECK(button.focused());

    // Нажата на кнопке, отпущена мимо - не срабатывает.
    pointerDown(Vec2(50.0f, 30.0f));
    pointerUp(Vec2(300.0f, 200.0f));
    CHECK(pressed == 1);

    press(Key::Enter);
    CHECK(pressed == 2);

    button.setDisabled(true);
    click(Vec2(50.0f, 30.0f));
    button.press();
    CHECK(pressed == 2);
    CHECK_FALSE(button.focused());

    // Минимальный размер - текст и отступы стиля.
    scene.system<UiSystem>()->layout();
    CHECK(button.minimumSize().x > 32.0f);
}

TEST_CASE_FIXTURE(Fixture, "Button: a toggle reports its state, a check box is a toggle")
{
    auto& toggle = add<Button>(*canvas, {Vec2(0.0f), Vec2(100.0f, 40.0f)});
    toggle.setToggleMode(true);
    std::vector<bool> states;
    toggle.onToggled
        .connect(
            *listener,
            [&](bool on) {
                states.push_back(on);
            }
        )
        .release();

    click(Vec2(20.0f));
    click(Vec2(20.0f));
    CHECK(states == std::vector<bool>{true, false});
    toggle.setToggled(true);
    CHECK(states.size() == 2);

    auto& check = add<CheckBox>(*canvas, {Vec2(0.0f, 100.0f), Vec2(200.0f, 40.0f)});
    check.setText("Shadows");
    click(Vec2(10.0f, 120.0f));
    CHECK(check.toggled());
}

TEST_CASE_FIXTURE(Fixture, "Node events: a persistent target is called when the button fires")
{
    auto& toggle = add<Button>(*canvas, {Vec2(0.0f), Vec2(100.0f, 40.0f)});
    toggle.setToggleMode(true);
    auto& other = add<Button>(*canvas, {Vec2(200.0f), Vec2(50.0f)});
    other.setToggleMode(true);
    // Метод без параметров слушает событие с любыми: переключатель жмёт другую кнопку.
    toggle.onToggled.setTargets(toggle, {{.target = {other.id(), 0}, .method = "press"}});

    click(Vec2(20.0f));
    CHECK(other.toggled());
    click(Vec2(20.0f));
    CHECK_FALSE(other.toggled());
}

TEST_CASE_FIXTURE(Fixture, "Slider: dragged and moved by keys, it reports the value")
{
    auto& slider = add<Slider>(*canvas, {Vec2(0.0f), Vec2(200.0f, 30.0f)});
    slider.setMaxValue(10.0f);
    slider.setStep(1.0f);
    std::vector<float> values;
    slider.onValueChanged
        .connect(
            *listener,
            [&](float value) {
                values.push_back(value);
            }
        )
        .release();
    scene.system<UiSystem>()->layout();

    // Ручка ходит между половинами своего размера от краёв: правый край - максимум.
    pointerDown(Vec2(199.0f, 15.0f));
    CHECK(slider.value() == doctest::Approx(10.0f));
    CHECK(slider.pressed());
    feeder.beginFrame();
    feeder.mouseMoved(Vec2(0.0f), Vec2(0.0f));
    frame(Vec2(1.0f, 15.0f));
    CHECK(slider.value() == doctest::Approx(0.0f));
    pointerUp(Vec2(1.0f, 15.0f));

    REQUIRE(slider.focused());
    press(Key::Right);
    press(Key::Right);
    press(Key::Left);
    CHECK(slider.value() == doctest::Approx(1.0f));
    CHECK(values == std::vector<float>{10.0f, 0.0f, 1.0f, 2.0f, 1.0f});

    // Значение - в пределах и по шагу.
    slider.setValue(3.4f);
    CHECK(slider.value() == doctest::Approx(3.0f));
    slider.setValue(99.0f);
    CHECK(slider.value() == doctest::Approx(10.0f));

    ProgressBar bar;
    bar.setMaxValue(4.0f);
    bar.setValue(1.0f);
    CHECK(bar.fraction() == doctest::Approx(0.25f));
    bar.setValue(9.0f);
    CHECK(bar.fraction() == doctest::Approx(1.0f));
}

TEST_CASE_FIXTURE(Fixture, "LineEdit: typed text, the caret, deleting, a limit and Enter")
{
    auto& field = add<LineEdit>(*canvas, {Vec2(0.0f), Vec2(300.0f, 40.0f)});
    std::vector<std::string> changes;
    std::string submitted;
    field.onTextChanged
        .connect(
            *listener,
            [&](const std::string& text) {
                changes.push_back(text);
            }
        )
        .release();
    field.onSubmitted
        .connect(
            *listener,
            [&](const std::string& text) {
                submitted = text;
            }
        )
        .release();
    click(Vec2(10.0f));
    REQUIRE(field.focused());

    type("Пр");
    type("ивет");
    CHECK(field.text() == "Привет");
    press(Key::Left);
    press(Key::Backspace);
    CHECK(field.text() == "Привт");
    press(Key::Home);
    press(Key::Delete);
    CHECK(field.text() == "ривт");
    CHECK(field.caret() == 0);
    press(Key::End);
    CHECK(field.caret() == field.text().size());

    field.setMaxLength(6);
    type("abc");
    CHECK(field.text() == "ривтab");
    press(Key::Enter);
    CHECK(submitted == "ривтab");
    CHECK(changes.size() == 5);

    // Щелчок в начало поля ставит каретку перед первым символом.
    click(Vec2(1.0f, 20.0f));
    CHECK(field.caret() == 0);

    CHECK(characterCount("ёж") == 2);
    CHECK(previousCharacter("ёж", 4) == 2);
    CHECK(nextCharacter("ёж", 0) == 2);
}

TEST_CASE_FIXTURE(Fixture, "Scroll: the content is clipped and scrolled by the wheel, the offset is reported")
{
    auto& scroll = add<Scroll>(*canvas, {Vec2(0.0f), Vec2(200.0f, 100.0f)});
    auto& list = scroll.addChild<VBox>();
    for (int i = 0; i < 10; ++i) {
        auto& row = list.addChild<Panel>();
        row.rectTransform().setMinSize({10.0f, 40.0f});
    }
    list.setSeparation(0.0f);
    std::vector<Vec2> offsets;
    scroll.onScrolled
        .connect(
            *listener,
            [&](const Vec2& offset) {
                offsets.push_back(offset);
            }
        )
        .release();
    scene.system<UiSystem>()->layout();

    CHECK(scroll.maxOffset() == Vec2(0.0f, 300.0f));
    CHECK(list.size() == Vec2(200.0f, 400.0f));

    feeder.beginFrame();
    feeder.wheelScrolled(-1.0f);
    frame(Vec2(50.0f));
    scene.system<UiSystem>()->layout();
    CHECK(scroll.offset().y == doctest::Approx(kScrollWheelStep));
    CHECK(list.position().y == doctest::Approx(-kScrollWheelStep));
    CHECK(offsets.size() == 1);
    // Колесо над прокруткой игра не видит.
    CHECK(input.wheelDelta() == 0.0f);

    scroll.setOffset({0.0f, 1000.0f});
    CHECK(scroll.offset().y == doctest::Approx(300.0f));

    // Ряды вне окна обрезаны: их пакет - с обрезкой по окну.
    UiDrawList drawn;
    drawUi(*scene.system<UiSystem>(), drawn);
    REQUIRE_FALSE(drawn.batches().empty());
    CHECK(drawn.batches().front().clip == Rect{Vec2(0.0f), Vec2(200.0f, 100.0f)});
}

TEST_CASE("UiDrawList: a box carries its shape to the shader, the radius fits the box")
{
    UiDrawList list;
    list.addBox(
        {Vec2(10.0f), Vec2(40.0f, 20.0f)},
        Vec4(1.0f),
        {.cornerRadius = 50.0f, .borderWidth = 2.0f, .borderColor = Vec4(0.5f)}
    );

    REQUIRE(list.vertices().size() == 6);
    const UiVertex& corner = list.vertices()[0];
    // Точка от середины, половина размера, радиус не больше половины стороны.
    CHECK(corner.uv == Vec2(-20.0f, -10.0f));
    CHECK(corner.box == Vec4(20.0f, 10.0f, 10.0f, 2.0f));
    CHECK(corner.borderColor == Vec4(0.5f));
    CHECK(list.batches().front().texture == 0);
}
