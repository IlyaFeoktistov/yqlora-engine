#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/input/Cursor.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputContext.hpp>
#include <yqlora/input/InputContexts.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/reflection/TypeRegistry.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>

#include <algorithm>
#include <functional>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;
constexpr std::string_view kUiGroup = "UI";

// Сцена в игре со стандартными действиями. Кадр как у игры: события,
// действия, стек контекстов, потом фазы сцены.
struct Fixture {
    Fixture()
    {
        settings.actions = defaultInputActions();
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
    }

    void frame(const std::function<void(InputFeeder&)>& events = {})
    {
        feeder.beginFrame();
        if (events) {
            events(feeder);
        }
        feeder.updateActions(settings);
        services.inputContexts().apply(input, services.cursor(), settings);
        scene.advance(kFrame);
    }

    // Контекст игрока: захваченный курсор, ходьба и обзор.
    InputContext& player()
    {
        return scene.root()->addChild<Node3D>("Player").addComponent<InputContext>();
    }

    // Меню: видимый курсор, только UI, игрок под ним стоит.
    InputContext& menu(int priority = 1)
    {
        auto& context = scene.root()->addChild<Node3D>("Menu").addComponent<InputContext>();
        context.setPriority(priority);
        context.setCursor(CursorMode::Visible);
        context.setGroups({std::string(kUiGroup)});
        context.setBlockLower(true);

        return context;
    }

    CursorMode cursor() const
    {
        return services.cursor().mode();
    }

    test::EngineRegistry registry;
    InputSettings settings;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    Scene scene{services};
};

void holdKey(InputFeeder& keys, Key key)
{
    keys.keyDown(key);
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "InputContext: without contexts every action works and the cursor is visible")
{
    frame([](InputFeeder& keys) {
        keys.keyDown(Key::D);
        keys.keyDown(Key::Space);
    });
    CHECK(cursor() == CursorMode::Visible);
    CHECK(input.actionValue("MoveX") == 1.0f);
    CHECK(input.wasActionPressed("Jump"));
    CHECK_FALSE(input.isActionMuted("Jump"));
    CHECK(input.isGroupActive(kGameplayInputGroup));
    CHECK(input.isGroupActive(kUiGroup));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: the player context locks the cursor and mouse movement still comes")
{
    player();
    // Контекст встаёт в стек в фазах этого кадра, итог - со следующего.
    frame();
    frame([](InputFeeder& mouse) {
        mouse.mouseMoved({0.0f, 0.0f}, {10.0f, 0.0f});
    });
    CHECK(cursor() == CursorMode::Locked);
    CHECK(input.actionDelta("LookX") > 0.0f);
    CHECK(input.isGroupActive(kGameplayInputGroup));
    CHECK(input.isGroupActive(kCameraInputGroup));
    CHECK_FALSE(input.isGroupActive(kUiGroup));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: a blocking menu shows the cursor, stops the player and gives everything back")
{
    player();
    InputContext& paused = menu();
    frame();
    const auto held = [](InputFeeder& keys) {
        holdKey(keys, Key::D);
        holdKey(keys, Key::Escape);
    };
    frame(held);
    CHECK(cursor() == CursorMode::Visible);
    CHECK(input.actionValue("MoveX") == 0.0f);
    CHECK(input.isActionMuted("MoveX"));
    CHECK_FALSE(input.isActionDown("Jump"));
    // Pause без группы работает под любым контекстом.
    CHECK(input.wasActionPressed("Pause"));
    CHECK_FALSE(input.isActionMuted("Pause"));
    CHECK(input.isGroupActive(kUiGroup));
    CHECK_FALSE(input.isGroupActive(kGameplayInputGroup));

    paused.setEnabled(false);
    frame(held);
    CHECK(cursor() == CursorMode::Locked);
    // Ось, которую держали через закрытие, возвращается сразу.
    CHECK(input.actionValue("MoveX") == 1.0f);
    CHECK_FALSE(input.isActionMuted("MoveX"));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: a button held through closing the menu waits for a new press")
{
    player();
    InputContext& paused = menu();
    frame();
    const auto jump = [](InputFeeder& keys) {
        holdKey(keys, Key::Space);
    };
    frame(jump);
    CHECK_FALSE(input.isActionDown("Jump"));

    paused.setEnabled(false);
    frame(jump);
    frame(jump);
    // Прыжок, закрывший меню, не заставит персонажа прыгнуть.
    CHECK_FALSE(input.isActionDown("Jump"));
    CHECK_FALSE(input.wasActionPressed("Jump"));
    CHECK_FALSE(input.isActionMuted("Jump"));

    frame([](InputFeeder& keys) {
        keys.keyUp(Key::Space);
    });
    CHECK_FALSE(input.wasActionReleased("Jump"));
    frame(jump);
    CHECK(input.isActionDown("Jump"));
    CHECK(input.wasActionPressed("Jump"));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: a button muted while held is released once")
{
    player();
    frame();
    frame([](InputFeeder& keys) {
        keys.keyDown(Key::LeftShift);
    });
    CHECK(input.wasActionPressed("Sprint"));

    menu();
    // Меню встаёт в стек в фазах кадра: глушит со следующего.
    frame();
    CHECK(input.isActionDown("Sprint"));
    frame();
    CHECK_FALSE(input.isActionDown("Sprint"));
    CHECK(input.wasActionReleased("Sprint"));
    frame();
    CHECK_FALSE(input.wasActionReleased("Sprint"));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: cursorHoldAction locks the cursor only while the action is held")
{
    InputContext& context = player();
    context.setCursorHoldAction("Aim");
    frame();
    CHECK(cursor() == CursorMode::Visible);

    frame([](InputFeeder& mouse) {
        mouse.mouseButtonDown(MouseButton::Right);
    });
    CHECK(cursor() == CursorMode::Locked);

    frame([](InputFeeder& mouse) {
        mouse.mouseButtonUp(MouseButton::Right);
    });
    CHECK(cursor() == CursorMode::Visible);
}

TEST_CASE_FIXTURE(Fixture, "InputContext: of equal priorities the one enabled later is on top")
{
    InputContext& first = player();
    InputContext& second = player();
    second.setCursor(CursorMode::Hidden);
    frame();
    frame();
    CHECK(cursor() == CursorMode::Hidden);

    first.setEnabled(false);
    frame();
    first.setEnabled(true);
    frame();
    frame();
    CHECK(cursor() == CursorMode::Locked);

    // Больший приоритет выше, кто бы ни включился позже.
    second.setPriority(1);
    frame();
    CHECK(cursor() == CursorMode::Hidden);
}

TEST_CASE_FIXTURE(Fixture, "InputContext: a context whose node left the scene gives its part back")
{
    player();
    InputContext& paused = menu();
    frame();
    frame();
    CHECK(cursor() == CursorMode::Visible);

    scene.destroy(*paused.owner());
    frame();
    frame();
    CHECK(cursor() == CursorMode::Locked);
    CHECK_FALSE(input.isActionMuted("MoveX"));
}

TEST_CASE_FIXTURE(Fixture, "InputContext: switched from code it acts like switched in the inspector")
{
    player();
    InputContext& paused = menu();
    frame();
    frame();
    CHECK(cursor() == CursorMode::Visible);

    // Инспектор пишет свойство через реестр, код - сеттером.
    const auto properties = registry.properties(*registry.find<InputContext>());
    const auto enabled = std::ranges::find(properties, "enabled", &Property::name);
    REQUIRE(enabled != properties.end());
    CHECK((*enabled)->set(paused, PropertyValue(false)));
    frame();
    frame();
    CHECK(cursor() == CursorMode::Locked);

    paused.setEnabled(true);
    frame();
    frame();
    CHECK(cursor() == CursorMode::Visible);
    paused.setBlockLower(false);
    frame();
    CHECK(input.isGroupActive(kGameplayInputGroup));
}

TEST_CASE("InputSettings: standard actions have their groups, Pause none")
{
    const auto actions = defaultInputActions();
    const auto groupOf = [&](std::string_view name) {
        return std::ranges::find(actions, name, &InputAction::name)->group;
    };
    CHECK(groupOf("MoveX") == kGameplayInputGroup);
    CHECK(groupOf("Jump") == kGameplayInputGroup);
    CHECK(groupOf("LookX") == kCameraInputGroup);
    CHECK(groupOf("Zoom") == kCameraInputGroup);
    CHECK(groupOf("Pause").empty());
    CHECK(groupOf(kUiAcceptAction) == kUiInputGroup);
    CHECK(groupOf("Throttle") == kVehicleInputGroup);
    CHECK(groupOf("Steer") == kVehicleInputGroup);

    const auto groups = inputActionGroups(actions);
    CHECK(
        groups
        == std::vector<std::string>{
            std::string(kCameraInputGroup),
            std::string(kGameplayInputGroup),
            std::string(kUiInputGroup),
            std::string(kVehicleInputGroup),
        }
    );
}
