#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/core/PlayerChoices.hpp>
#include <yqlora/i18n/Localization.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputBindings.hpp>
#include <yqlora/input/InputControl.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/ui/InteractionPrompt.hpp>

#include <string>

using namespace yqlora;

namespace {

// Ввод игры и его привязки, кадр за кадром, как в приложении.
struct Fixture {
    test::EngineRegistry registry;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    InputBindings& bindings = services.inputBindings();

    // Начало кадра: события из press, затем привязки и действия.
    template <typename Press>
    void frame(Press&& press)
    {
        feeder.beginFrame();
        press();
        bindings.update(feeder);
        feeder.updateActions(bindings.actions());
    }

    void frame()
    {
        frame([] {
        });
    }

    // Нажать и отпустить клавишу за два кадра.
    void tap(Key key)
    {
        frame([&] {
            feeder.keyDown(key);
        });
        frame([&] {
            feeder.keyUp(key);
        });
    }
};

} // namespace

TEST_CASE_FIXTURE(Fixture, "Input bindings: a rebound action fires on the new key and not on the old one")
{
    CHECK(bindings.bindings("Jump").front().control == "Space");
    REQUIRE(bindings.rebind("Jump", 0));
    CHECK(bindings.waiting());

    // Нажатие, которым задают привязку, в игре не срабатывает, даже зажатое.
    frame([&] {
        feeder.keyDown(Key::J);
    });
    CHECK(bindings.result().status == RebindStatus::Bound);
    CHECK(bindings.result().control == "J");
    CHECK_FALSE(input.wasActionPressed("Jump"));
    frame();
    CHECK_FALSE(input.wasActionPressed("Jump"));
    frame([&] {
        feeder.keyUp(Key::J);
    });

    frame([&] {
        feeder.keyDown(Key::J);
    });
    CHECK(input.wasActionPressed("Jump"));
    frame([&] {
        feeder.keyUp(Key::J);
        feeder.keyDown(Key::Space);
    });
    CHECK_FALSE(input.isActionDown("Jump"));
    // Привязка геймпада осталась как была.
    CHECK(bindings.bindings("Jump").at(1).control == "GamepadSouth");
}

TEST_CASE_FIXTURE(Fixture, "Input bindings: a key of another action of the group is refused, of another group taken")
{
    REQUIRE(bindings.rebind("Jump", 0));
    // E - у Interact, той же группы Gameplay.
    tap(Key::E);
    CHECK(bindings.result().status == RebindStatus::Refused);
    CHECK(bindings.result().conflict == "Interact");
    CHECK(bindings.bindings("Jump").front().control == "Space");

    // Enter - у UiAccept другой группы: годится.
    REQUIRE(bindings.rebind("Jump", 0));
    tap(Key::Enter);
    CHECK(bindings.result().status == RebindStatus::Bound);
    CHECK(bindings.bindings("Jump").front().control == "Enter");
}

TEST_CASE_FIXTURE(Fixture, "Input bindings: a gamepad binding waits for the gamepad, Escape cancels")
{
    feeder.gamepadConnected(true);
    REQUIRE(bindings.rebind("Jump", 1));
    // Клавиша для привязки геймпада не годится.
    tap(Key::K);
    CHECK(bindings.waiting());
    frame([&] {
        feeder.gamepadButtonDown(GamepadButton::North);
    });
    CHECK(bindings.result().status == RebindStatus::Bound);
    CHECK(bindings.bindings("Jump").at(1).control == "GamepadNorth");

    REQUIRE(bindings.rebind("Jump", 0));
    tap(Key::Escape);
    CHECK(bindings.result().status == RebindStatus::Cancelled);
    // Escape отмены не открывает меню паузы.
    CHECK_FALSE(input.wasActionPressed("Pause"));
    CHECK(bindings.bindings("Jump").front().control == "Space");

    CHECK_FALSE(bindings.rebind("Missing", 0));
    CHECK_FALSE(bindings.rebind("Jump", 5));
}

TEST_CASE_FIXTURE(Fixture, "Input bindings: clear, a new binding at the end, reset returns to the project")
{
    const std::uint64_t before = bindings.revision();
    REQUIRE(bindings.clear("Jump", 0));
    CHECK(bindings.bindings("Jump").front().control.empty());
    frame([&] {
        feeder.keyDown(Key::Space);
    });
    CHECK_FALSE(input.isActionDown("Jump"));
    frame([&] {
        feeder.keyUp(Key::Space);
    });

    REQUIRE(bindings.rebind("Jump", 2));
    tap(Key::J);
    CHECK(bindings.bindings("Jump").size() == 3);
    CHECK(bindings.revision() > before);

    bindings.reset("Jump");
    CHECK(bindings.bindings("Jump").front().control == "Space");
    CHECK(bindings.bindings("Jump").size() == 2);
    REQUIRE(bindings.clear("Fire", 0));
    bindings.resetAll();
    CHECK(bindings.choices().empty());
}

TEST_CASE_FIXTURE(Fixture, "Input bindings: the choices go to the file and back and work after a restart")
{
    REQUIRE(bindings.rebind("Jump", 0));
    tap(Key::J);
    REQUIRE(bindings.clear("Fire", 1));
    const auto file = test::freshDirectory("input_choices") / std::string(kUserSettingsFile);
    REQUIRE(writePlayerChoices(services, file));

    // Новый запуск: службы с нуля читают файл.
    Input restarted;
    InputFeeder restartedFeeder(restarted);
    EngineServices again(restarted, registry);
    readPlayerChoices(again, file);
    CHECK(again.inputBindings().bindings("Jump").front().control == "J");
    CHECK(again.inputBindings().bindings("Fire").at(1).control.empty());
    restartedFeeder.beginFrame();
    restartedFeeder.keyDown(Key::J);
    restartedFeeder.updateActions(again.inputBindings().actions());
    CHECK(restarted.wasActionPressed("Jump"));

    // Чужое в файле - не выбор.
    CHECK(inputChoicesFromJson(nlohmann::json{{"Jump", {{"x", "J"}, {"0", 5}}}, {"Fire", "MouseLeft"}}).empty());
}

TEST_CASE("Control labels: in the language of the player, gamepad buttons by the gamepad")
{
    Localization localization(YQLORA_LOCALES_DIR);
    REQUIRE(localization.load("ru"));
    Localization::setActive(&localization);
    CHECK(controlLabel("Space") == "Пробел");
    CHECK(controlLabel("MouseLeft") == "Левая кнопка мыши");
    CHECK(controlLabel("GamepadSouth") == "A");
    CHECK(controlLabel("GamepadSouth", GamepadStyle::PlayStation) == "Крест");
    CHECK(controlLabel("GamepadSouth", GamepadStyle::Nintendo) == "B");
    // Без своей подписи у стиля - общая.
    CHECK(controlLabel("GamepadDpadUp", GamepadStyle::PlayStation) == "Крестовина вверх");
    CHECK(controlLabel("F5") == "F5");
    CHECK(controlLabel("Nonsense") == "Nonsense");
    for (const InputControl& control : allInputControls()) {
        CHECK(!controlLabel(controlName(control)).empty());
    }

    InputSettings settings;
    CHECK(interactionPromptText(settings, "Interact", "Open", true, GamepadStyle::PlayStation) == "[Квадрат] Open");
    Localization::setActive(nullptr);
}
