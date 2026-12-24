#include "yqlora/ui/MenuActions.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiScreens.hpp"

namespace yqlora {

UiScreens* MenuActions::screens() const
{
    Scene* current = owner()->scene();
    if (!current) {
        return nullptr;
    }
    if (UiScreens* own = owner()->findComponentInParent<UiScreens>()) {
        return own;
    }
    for (UiScreens* first : current->components<UiScreens>()) {
        return first;
    }

    return nullptr;
}

void MenuActions::loadScene()
{
    SceneRequests* requests = owner()->scene() ? owner()->scene()->system<SceneRequests>() : nullptr;
    if (!requests || targetScene.id == 0) {
        log::warn("MenuActions on '{}': no scene to load", owner()->name());

        return;
    }
    if (inBackground) {
        requests->loadAsync(targetScene);
    } else {
        requests->load(targetScene);
    }
}

void MenuActions::openScreen()
{
    UiScreens* stack = screens();
    if (!stack) {
        log::warn("MenuActions on '{}': no UiScreens on the canvas", owner()->name());

        return;
    }
    if (screenNode.id != 0) {
        if (Node* node = owner()->scene()->find(screenNode)) {
            stack->push(*node);
        }
    } else if (screen.id != 0) {
        stack->push(screen);
    }
}

void MenuActions::closeScreen()
{
    if (UiScreens* stack = screens()) {
        stack->pop();
    }
}

void MenuActions::closeAllScreens()
{
    if (UiScreens* stack = screens()) {
        stack->popAll();
    }
}

void MenuActions::quitGame()
{
    if (SceneRequests* requests = owner()->scene() ? owner()->scene()->system<SceneRequests>() : nullptr) {
        requests->quit();
    }
}

void MenuActions::onUpdate(float /*deltaSeconds*/)
{
    if (openOnAction.empty() || !owner()->scene()->services().input().wasActionPressed(openOnAction)) {
        return;
    }
    if (UiScreens* stack = screens(); stack && stack->size() == 0) {
        openScreen();
    }
}

} // namespace yqlora
