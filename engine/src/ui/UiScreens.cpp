#include "yqlora/ui/UiScreens.hpp"

#include "yqlora/input/InputContext.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiScreen.hpp"

#include <algorithm>
#include <string>

namespace yqlora {

namespace {

// Первый элемент ветки, что принимает фокус, в порядке дерева.
Control* firstFocusable(Node& node)
{
    for (const auto& child : node.children()) {
        if (!child->activeInHierarchy()) {
            continue;
        }
        if (auto* control = dynamic_cast<Control*>(child.get());
            control && control->focusable() && !control->disabled()) {
            return control;
        }
        if (Control* found = firstFocusable(*child)) {
            return found;
        }
    }

    return nullptr;
}

} // namespace

Node* UiScreens::push(const Ref<Prefab>& screen)
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    Node* created = scene ? scene->instantiate(screen, *owner()) : nullptr;
    if (created) {
        open(*created, true);
    }

    return created;
}

void UiScreens::push(Node& screen)
{
    screen.setActive(true);
    open(screen, false);
}

void UiScreens::open(Node& node, bool instantiated)
{
    auto* screen = node.getComponent<UiScreen>();
    if (!screen) {
        screen = &node.addComponent<UiScreen>();
    }
    screen->m_open = true;
    screen->m_instantiated = instantiated;
    UiInputSystem* input = node.scene() ? node.scene()->system<UiInputSystem>() : nullptr;
    const Control* focused = input ? input->focused() : nullptr;
    screen->m_returnFocus = focused ? focused->id() : 0;
    if (screen->needsCursor()) {
        InputContext& context = node.addComponent<InputContext>();
        context.setCursor(CursorMode::Visible);
        context.setGroups({std::string(kUiInputGroup)});
        context.setBlockLower(true);
        context.setPriority(kScreenInputPriority);
        screen->m_context = &context;
    }
    m_stack.push_back(node.id());
    if (input) {
        Control* first = dynamic_cast<Control*>(node.scene()->find(screen->firstFocus().id));
        input->setFocus(first ? first : firstFocusable(node));
    }
    updatePause();
    screen->onOpened.emit();
}

bool UiScreens::pop()
{
    if (m_stack.empty()) {
        return false;
    }
    const NodeId id = m_stack.back();
    m_stack.pop_back();
    UiScreen* screen = screenOf(id);
    if (!screen) {
        updatePause();

        return true;
    }
    Node& node = *screen->owner();
    Scene* scene = node.scene();
    screen->m_open = false;
    if (screen->m_context) {
        scene->destroy(*screen->m_context);
        screen->m_context = nullptr;
    }
    if (UiInputSystem* input = scene->system<UiInputSystem>()) {
        input->setFocus(dynamic_cast<Control*>(scene->find(screen->m_returnFocus)));
    }
    updatePause();
    screen->onClosed.emit();
    if (screen->m_instantiated) {
        scene->destroy(node);
    } else {
        node.setActive(false);
    }

    return true;
}

void UiScreens::popAll()
{
    while (pop()) {
    }
}

Node* UiScreens::top() const
{
    const UiScreen* screen = m_stack.empty() ? nullptr : screenOf(m_stack.back());

    return screen ? screen->owner() : nullptr;
}

int UiScreens::size() const
{
    return static_cast<int>(m_stack.size());
}

Node* UiScreens::modalTop() const
{
    for (auto it = m_stack.rbegin(); it != m_stack.rend(); ++it) {
        if (const UiScreen* screen = screenOf(*it); screen && screen->modal()) {
            return screen->owner();
        }
    }

    return nullptr;
}

UiScreen* UiScreens::screenOf(NodeId id) const
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    Node* node = scene ? scene->find(id) : nullptr;

    return node ? node->getComponent<UiScreen>() : nullptr;
}

void UiScreens::updatePause()
{
    Scene* scene = owner() ? owner()->scene() : nullptr;
    if (!scene) {
        return;
    }
    const bool pausing = std::ranges::any_of(m_stack, [&](NodeId id) {
        const UiScreen* screen = screenOf(id);

        return screen && screen->pausesGame();
    });
    if (pausing && !m_pausing) {
        m_scaleBefore = scene->time().scale();
        scene->time().setScale(0.0f);
    } else if (!pausing && m_pausing) {
        scene->time().setScale(m_scaleBefore);
    }
    m_pausing = pausing;
}

void UiScreens::onExitScene()
{
    // Холст ушёл: пауза, которую держали экраны, снимается.
    if (m_pausing && owner() && owner()->scene()) {
        owner()->scene()->time().setScale(m_scaleBefore);
    }
    m_pausing = false;
    m_stack.clear();
}

} // namespace yqlora
