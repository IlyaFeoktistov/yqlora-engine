#include "EngineRegistry.hpp"

#include <doctest/doctest.h>

#include <yqlora/core/EngineServices.hpp>
#include <yqlora/gameplay/Interactable.hpp>
#include <yqlora/gameplay/Interactor.hpp>
#include <yqlora/input/Input.hpp>
#include <yqlora/input/InputSettings.hpp>
#include <yqlora/physics/BoxCollider.hpp>
#include <yqlora/platform/InputFeeder.hpp>
#include <yqlora/scene/Node3D.hpp>
#include <yqlora/scene/Scene.hpp>
#include <yqlora/scene/Transform3D.hpp>
#include <yqlora/ui/InteractionPrompt.hpp>
#include <yqlora/ui/UiCanvas.hpp>

#include <algorithm>
#include <functional>
#include <string>

using namespace yqlora;

namespace {

constexpr float kFrame = 1.0f / 60.0f;

// Игрок в начале координат смотрит вдоль -Z, камера у него на высоте глаз.
struct Fixture {
    Fixture()
    {
        settings.actions = defaultInputActions();
        scene.setPlaying(true);
        scene.createRoot<Node3D>("Root");
        player = &scene.root()->addChild<Node3D>("Player");
        eye = &player->addChild<Node3D>("Eye");
        eye->transform().setPosition({0.0f, 1.6f, 0.0f});
        interactor = &player->addComponent<Interactor>();
        interactor->setCamera(NodeRef{eye->id()});
    }

    Node3D& box(const std::string& name, const Vec3& center, const Vec3& size = Vec3(0.5f))
    {
        auto& node = scene.root()->addChild<Node3D>(name);
        node.transform().setPosition(center);
        node.addComponent<BoxCollider>().setSize(size);

        return node;
    }

    Interactable& item(const std::string& name, const Vec3& center)
    {
        return box(name, center).addComponent<Interactable>();
    }

    void frame(const std::function<void(InputFeeder&)>& events = {})
    {
        feeder.beginFrame();
        if (events) {
            events(feeder);
        }
        feeder.updateActions(settings);
        scene.advance(kFrame);
    }

    void run(float seconds, const std::function<void(InputFeeder&)>& events = {})
    {
        for (int i = 0; i < static_cast<int>(seconds / kFrame); ++i) {
            frame(events);
        }
    }

    NodeRef current() const
    {
        return interactor->current();
    }

    test::EngineRegistry registry;
    InputSettings settings;
    Input input;
    InputFeeder feeder{input};
    EngineServices services{input, registry};
    Scene scene{services};
    Node3D* player = nullptr;
    Node3D* eye = nullptr;
    Interactor* interactor = nullptr;
    // Счётчики событий живут дольше сцены: снятие выбора при её разрушении
    // тоже приходит подписчикам.
    int opened = 0;
    int focused = 0;
    int unfocused = 0;
    int changes = 0;
};

void holdE(InputFeeder& keys)
{
    keys.keyDown(Key::E);
}

void releaseE(InputFeeder& keys)
{
    keys.keyUp(Key::E);
}

} // namespace

TEST_CASE_FIXTURE(Fixture, "Interactor: Look picks the item under the screen centre, a wall in between blocks it")
{
    interactor->setMode(InteractMode::Look);
    Interactable& lever = item("Lever", {0.0f, 1.6f, -2.0f});
    item("Aside", {1.5f, 1.6f, -1.0f});
    frame();
    CHECK(current().id == lever.owner()->id());

    Node3D& wall = box("Wall", {0.0f, 1.6f, -1.0f}, {2.0f, 2.0f, 0.1f});
    frame();
    CHECK(current().id == 0);

    scene.destroy(wall);
    frame();
    // Дальше distance - не выбирается.
    dynamic_cast<Node3D*>(lever.owner())->transform().setPosition({0.0f, 1.6f, -5.0f});
    frame();
    CHECK(current().id == 0);
}

TEST_CASE_FIXTURE(Fixture, "Interactor: Look from a camera behind the player reaches from the player, through triggers")
{
    // Камера от третьего лица в 5 м за игроком: до предмета перед игроком
    // луч длиннее distance, а считается дальность от игрока.
    interactor->setMode(InteractMode::Look);
    eye->transform().setPosition({0.0f, 1.6f, 5.0f});
    Interactable& crate = item("Crate", {0.0f, 1.6f, -1.5f});
    item("Aside", {1.5f, 1.6f, -0.5f});
    // Зона подсказки на пути луча его не останавливает.
    box("Hint Zone", {0.0f, 1.6f, 1.0f}, Vec3(3.0f)).getComponent<BoxCollider>()->setTrigger(true);
    frame();
    CHECK(current().id == crate.owner()->id());

    // Тот же предмет дальше distance от игрока - нет, хоть луч и достал бы.
    dynamic_cast<Node3D*>(crate.owner())->transform().setPosition({0.0f, 1.6f, -3.5f});
    frame();
    CHECK(current().id == 0);
}

TEST_CASE_FIXTURE(Fixture, "Interactor: Nearby picks the nearest in the cone, not one behind")
{
    Interactable& far = item("Far", {0.0f, 0.5f, -2.0f});
    item("Behind", {0.0f, 0.5f, 1.0f});
    frame();
    CHECK(current().id == far.owner()->id());

    Interactable& near = item("Near", {0.3f, 0.5f, -1.0f});
    frame();
    CHECK(current().id == near.owner()->id());

    // Повернулся спиной: впереди теперь только тот, что был сзади.
    player->transform().setRotationDegrees({0.0f, 180.0f, 0.0f});
    frame();
    CHECK(scene.find(current())->name() == "Behind");
}

TEST_CASE_FIXTURE(Fixture, "Interactor: Ahead picks in a sphere in front along the camera, its tilt does not matter")
{
    // Камера от третьего лица сзади-сверху смотрит вниз вдоль -Z, игрок
    // развёрнут боком: сфера идёт по камере, а не по игроку.
    interactor->setMode(InteractMode::Ahead);
    auto& view = scene.root()->addChild<Node3D>("View");
    view.transform().setPosition({0.0f, 3.0f, 5.0f});
    view.transform().setRotationDegrees({-30.0f, 0.0f, 0.0f});
    interactor->setCamera(NodeRef{view.id()});
    player->transform().setRotationDegrees({0.0f, 90.0f, 0.0f});
    Interactable& ahead = item("Ahead", {0.0f, 0.5f, -1.5f});
    item("Behind", {0.0f, 0.5f, 1.0f});
    item("Aside", {-1.5f, 0.5f, 0.0f});
    frame();
    CHECK(current().id == ahead.owner()->id());

    // Ближе к середине сферы, чем первый.
    Interactable& middle = item("Middle", {0.0f, 0.2f, -1.25f});
    frame();
    CHECK(current().id == middle.owner()->id());

    // Дальше diameter = distance - нет.
    scene.destroy(*middle.owner());
    dynamic_cast<Node3D*>(ahead.owner())->transform().setPosition({0.0f, 0.5f, -3.5f});
    frame();
    CHECK(current().id == 0);
}

TEST_CASE_FIXTURE(Fixture, "Interactor: a press interacts at once, holdTime only after holding, a release resets")
{
    Interactable& door = item("Door", {0.0f, 0.5f, -1.0f});
    door.onInteract
        .connect(
            door,
            [&](const NodeRef& who) {
                CHECK(who.id == player->id());
                ++opened;
            }
        )
        .release();
    frame();
    frame(holdE);
    CHECK(opened == 1);
    // Держать нажатую - не повторять.
    run(0.5f, holdE);
    CHECK(opened == 1);
    frame(releaseE);

    door.setHoldTime(1.0f);
    run(0.5f, holdE);
    CHECK(opened == 1);
    CHECK(door.holdProgress() == doctest::Approx(0.5f).epsilon(0.05));
    frame(releaseE);
    CHECK(door.holdProgress() == 0.0f);
    run(0.5f, holdE);
    CHECK(opened == 1);
    run(0.6f, holdE);
    CHECK(opened == 2);
    // Сработало - до отпускания не повторяется.
    run(1.2f, holdE);
    CHECK(opened == 2);

    // Код взаимодействует и при выключенном вводе.
    interactor->setInputEnabled(false);
    frame(holdE);
    interactor->interact();
    CHECK(opened == 3);
}

TEST_CASE_FIXTURE(Fixture, "Interactor: a disabled item is not picked, focus events come once per change")
{
    Interactable& chest = item("Chest", {0.0f, 0.5f, -1.0f});
    chest.onFocused
        .connect(
            chest,
            [&] {
                ++focused;
            }
        )
        .release();
    chest.onUnfocused
        .connect(
            chest,
            [&] {
                ++unfocused;
            }
        )
        .release();
    interactor->onFocusChanged
        .connect(
            *interactor,
            [&](const NodeRef& /*item*/) {
                ++changes;
            }
        )
        .release();
    run(0.2f);
    CHECK(focused == 1);
    CHECK(chest.isFocused());
    CHECK(changes == 1);

    chest.setEnabled(false);
    run(0.2f);
    CHECK(current().id == 0);
    CHECK(unfocused == 1);
    CHECK(changes == 2);

    chest.setEnabled(true);
    run(0.2f);
    CHECK(focused == 2);
    CHECK(changes == 3);
}

TEST_CASE_FIXTURE(
    Fixture,
    "InteractionPrompt: the key of the current binding, the new one after rebinding, hidden without an item"
)
{
    auto& canvas = scene.root()->addChild<UiCanvas>("Hud");
    auto& prompt = canvas.addChild<InteractionPrompt>();
    CHECK(prompt.shownText().empty());

    Interactable& chest = item("Chest", {0.0f, 0.5f, -1.5f});
    chest.setPrompt("Open");
    chest.setHoldTime(1.0f);
    frame();
    REQUIRE(current().id != 0);
    // Без проекта действия - стандартные: Interact на E.
    CHECK(prompt.shownText() == "[E] Open");

    InputSettings rebound;
    rebound.actions = defaultInputActions();
    auto interact = std::ranges::find(rebound.actions, "Interact", &InputAction::name);
    interact->bindings = {{"F"}, {"GamepadNorth"}};
    CHECK(interactionPromptText(rebound, "Interact", "Open", false) == "[F] Open");
    CHECK(interactionPromptText(rebound, "Interact", "Open", true) == "[GamepadNorth] Open");
    CHECK(interactionPromptText(rebound, "Missing", "Open", false) == "Open");

    // Круг удержания идёт по holdTime: половина секунды из секунды.
    run(0.5f, holdE);
    CHECK(prompt.holdProgress() == doctest::Approx(0.5f).epsilon(0.05));

    chest.owner()->setActive(false);
    frame(releaseE);
    CHECK(prompt.shownText().empty());
    CHECK(prompt.holdProgress() == 0.0f);
}
