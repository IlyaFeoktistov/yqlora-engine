#include "yqlora/ui/UiInputSystem.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/input/Cursor.hpp"

#include "yqlora/input/Input.hpp"
#include "yqlora/input/InputControl.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/platform/InputFeeder.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiScreens.hpp"
#include "yqlora/ui/UiSystem.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>

namespace yqlora {

namespace {

// Поперечное расстояние до соседа дороже продольного: из двух кнопок
// стрелка "вниз" ведёт к той, что ровнее под нынешней.
constexpr float kAcrossWeight = 2.0f;

// Элементы ветки под точкой, сверху вниз: дети нарисованы поверх родителя,
// поздние - поверх ранних.
void collectAt(
    const Control& control,
    const Mat3& parent,
    std::optional<Rect> clip,
    const Vec2& screen,
    std::vector<Control*>& found
)
{
    const Mat3 transform = parent * control.localTransform();
    if (control.clipChildren()) {
        const Rect bounds = transformedBounds(transform, control.rect());
        clip = clip ? intersection(*clip, bounds) : bounds;
    }
    std::vector<Control*> children = controlsUnder(control);
    for (auto it = children.rbegin(); it != children.rend(); ++it) {
        collectAt(**it, transform, clip, screen, found);
    }
    const bool visible = !clip || clip->contains(screen);
    if (visible && control.pointerFilter() != PointerFilter::Ignore
        && control.rect().contains(math::transformPoint(glm::inverse(transform), screen))) {
        found.push_back(const_cast<Control*>(&control));
    }
}

// Центр элемента на экране: по нему ищется сосед для фокуса.
Vec2 screenCenter(const Control& control)
{
    return transformedBounds(controlToScreen(control), control.rect()).center();
}

Vec2 directionOf(FocusDirection direction)
{
    switch (direction) {
    case FocusDirection::Up: return {0.0f, -1.0f};
    case FocusDirection::Down: return {0.0f, 1.0f};
    case FocusDirection::Left: return {-1.0f, 0.0f};
    case FocusDirection::Right: break;
    }

    return {1.0f, 0.0f};
}

// Экранные прямоугольники a и b перекрываются поперёк направления axis.
bool overlapAcross(const Control& a, const Control& b, const Vec2& axis)
{
    const Rect first = transformedBounds(controlToScreen(a), a.rect());
    const Rect second = transformedBounds(controlToScreen(b), b.rect());
    const int across = axis.x != 0.0f ? 1 : 0;

    return first.min()[across] < second.max()[across] && second.min()[across] < first.max()[across];
}

bool isInBranch(const Node& node, const Node& root)
{
    for (const Node* at = &node; at; at = at->parent()) {
        if (at == &root) {
            return true;
        }
    }

    return false;
}

void collectFocusable(const Node& node, std::vector<Control*>& found)
{
    std::ranges::copy_if(controlsInBranch(node), std::back_inserter(found), &Control::focusable);
}

} // namespace

std::vector<Control*> controlsAt(const UiSystem& system, const Vec2& screen)
{
    std::vector<Control*> under;
    const auto canvases = system.canvases();
    for (auto it = canvases.rbegin(); it != canvases.rend(); ++it) {
        const UiCanvas& canvas = **it;
        if (!canvas.activeInHierarchy()) {
            continue;
        }
        std::vector<Control*> top = controlsUnder(canvas);
        for (auto control = top.rbegin(); control != top.rend(); ++control) {
            collectAt(**control, canvasTransform(canvas), std::nullopt, screen, under);
        }
    }
    std::vector<Control*> result;
    for (Control* control : under) {
        result.push_back(control);
        if (control->pointerFilter() == PointerFilter::Stop) {
            break;
        }
    }

    return result;
}

Mat3 controlToScreen(const Control& control)
{
    Mat3 transform = control.localTransform();
    for (Node* node = control.parent(); node; node = node->parent()) {
        if (const auto* canvas = dynamic_cast<const UiCanvas*>(node)) {
            return canvasTransform(*canvas) * transform;
        }
        if (const auto* parent = dynamic_cast<const Control*>(node)) {
            transform = parent->localTransform() * transform;
        }
    }

    return transform;
}

Vec2 screenToControl(const Control& control, const Vec2& screen)
{
    return math::transformPoint(glm::inverse(controlToScreen(control)), screen);
}

Control* UiInputSystem::resolve(NodeId id) const
{
    if (id == 0) {
        return nullptr;
    }
    auto* control = dynamic_cast<Control*>(scene().find(id));

    return control && control->activeInHierarchy() && control->canvas() ? control : nullptr;
}

Control* UiInputSystem::focused() const
{
    return resolve(m_focused);
}

Control* UiInputSystem::hovered() const
{
    return resolve(m_hovered);
}

void UiInputSystem::setFocus(Control* control)
{
    if (control && (!control->focusable() || control->disabled())) {
        return;
    }
    Control* previous = focused();
    if (previous == control) {
        return;
    }
    if (previous) {
        previous->m_focused = false;
        previous->onStateChanged();
        previous->onFocusExited.emit();
    }
    m_focused = control ? control->id() : 0;
    if (control) {
        control->m_focused = true;
        control->onStateChanged();
        control->onFocusEntered.emit();
    }
}

Control* UiInputSystem::controlAt(const Vec2& screen) const
{
    const UiSystem* ui = scene().system<UiSystem>();
    if (!ui) {
        return nullptr;
    }
    const std::vector<Control*> under = controlsAt(*ui, screen);

    return under.empty() ? nullptr : under.front();
}

Control* UiInputSystem::neighbour(const Control& from, FocusDirection direction) const
{
    if (Control* chosen = resolve(from.focusNeighbour(direction).id); chosen && chosen->focusable()) {
        return chosen;
    }
    const UiSystem* ui = scene().system<UiSystem>();
    if (!ui) {
        return nullptr;
    }
    std::vector<Control*> candidates;
    if (const Node* modal = modalScreen()) {
        collectFocusable(*modal, candidates);
        if (auto* root = dynamic_cast<Control*>(const_cast<Node*>(modal)); root && root->focusable()) {
            candidates.push_back(root);
        }
    } else {
        for (const UiCanvas* canvas : ui->canvases()) {
            if (canvas->activeInHierarchy()) {
                collectFocusable(*canvas, candidates);
            }
        }
    }
    const Vec2 axis = directionOf(direction);
    const Vec2 origin = screenCenter(from);
    Control* best = nullptr;
    float bestScore = std::numeric_limits<float>::max();
    for (Control* candidate : candidates) {
        if (candidate == &from || candidate->disabled()) {
            continue;
        }
        const Vec2 offset = screenCenter(*candidate) - origin;
        const float along = glm::dot(offset, axis);
        if (along <= 0.0f) {
            continue;
        }
        const float across = std::abs(offset.x * axis.y - offset.y * axis.x);
        // В ту сторону: в пределах 45 градусов или напротив (перекрываются
        // поперёк). Иначе кнопка чуть ниже, но далеко сбоку была бы "внизу".
        if (across > along && !overlapAcross(from, *candidate, axis)) {
            continue;
        }
        const float score = along + across * kAcrossWeight;
        if (score < bestScore) {
            bestScore = score;
            best = candidate;
        }
    }

    return best;
}

void UiInputSystem::openPopup(Control& control)
{
    if (resolve(m_popup) != &control) {
        closePopup();
    }
    m_popup = control.id();
}

void UiInputSystem::closePopup()
{
    Control* current = resolve(m_popup);
    m_popup = 0;
    if (current) {
        current->onPopupClosed();
    }
}

bool UiInputSystem::handlePopup(InputFeeder& input, const Vec2& pointer)
{
    Control* owner = resolve(m_popup);
    if (!owner) {
        m_popup = 0;

        return false;
    }
    const Vec2 position = screenToControl(*owner, pointer);
    owner->onPopupPointerMove(position);
    const Input& state = input.input();
    for (std::size_t i = 0; i < kButtonCount; ++i) {
        const auto button = static_cast<MouseButton>(i);
        if (state.wasMouseButtonPressed(button)) {
            input.take(button);
            m_blocked[i] = true;
            if (!owner->onPopupPointerDown(button, position)) {
                closePopup();
            }
        }
    }
    if (state.wheelDelta() != 0.0f) {
        input.takeWheel();
    }
    setHovered(nullptr);

    return true;
}

bool UiInputSystem::wantsTextInput() const
{
    const Control* control = focused();

    return control && control->wantsText();
}

void UiInputSystem::setHovered(Control* control)
{
    Control* previous = hovered();
    if (previous == control) {
        return;
    }
    if (previous) {
        previous->m_hovered = false;
        previous->onStateChanged();
        previous->onPointerExited.emit();
    }
    m_hovered = control ? control->id() : 0;
    if (control) {
        control->m_hovered = true;
        control->onStateChanged();
        control->onPointerEntered.emit();
    }
}

void UiInputSystem::handleInput(InputFeeder& input, const InputSettings& settings, std::optional<Vec2> pointer)
{
    if (UiSystem* ui = scene().system<UiSystem>()) {
        ui->layout();
    }
    // Элемент, ушедший из сцены или выключенный, теряет фокус и захват.
    if (m_focused != 0 && !focused()) {
        m_focused = 0;
    }
    // Курсор захвачен (мышь крутит камеру): невидимый, он стоит где-то над
    // интерфейсом, и элементы под ним забирали бы у игры щелчки и колесо.
    if (scene().services().cursor().mode() == CursorMode::Locked) {
        pointer.reset();
    }
    m_pointer = pointer;
    releaseCapture(input, pointer);
    // Фокус ушёл от владельца окна (Tab, скрипт): окно закрывается.
    if (const Control* owner = popup(); owner && !owner->focused()) {
        closePopup();
    }
    if (pointer && handlePopup(input, *pointer)) {
        // Всплывающее окно забрало указатель.
    } else if (pointer) {
        handlePointer(input, *pointer);
    } else {
        setHovered(nullptr);
    }
    handleFocusInput(input, settings);
    input.refreshActions(settings);
}

void UiInputSystem::releaseCapture(InputFeeder& input, std::optional<Vec2> pointer)
{
    const Input& state = input.input();
    for (std::size_t i = 0; i < kButtonCount; ++i) {
        const auto button = static_cast<MouseButton>(i);
        if (m_blocked[i]) {
            const bool released = state.wasMouseButtonReleased(button) || !state.isMouseButtonDown(button);
            input.take(button);
            m_blocked[i] = !released;
        }
    }
    Control* captured = resolve(m_captured);
    if (m_captured != 0 && !captured) {
        m_captured = 0;
    }
    if (!captured) {
        return;
    }
    const bool released = state.wasMouseButtonReleased(m_captureButton) || !state.isMouseButtonDown(m_captureButton);
    if (pointer) {
        captured->onPointerMove(screenToControl(*captured, *pointer));
    }
    if (released) {
        const Vec2 position = pointer ? screenToControl(*captured, *pointer) : Vec2(0.0f);
        const bool inside = pointer && controlAt(*pointer) == captured;
        captured->m_pressed = false;
        captured->onPointerUp(m_captureButton, position, inside);
        captured->onStateChanged();
        m_captured = 0;
    }
    input.take(m_captureButton);
}

void UiInputSystem::handlePointer(InputFeeder& input, const Vec2& pointer)
{
    const UiSystem* ui = scene().system<UiSystem>();
    std::vector<Control*> under = ui ? controlsAt(*ui, pointer) : std::vector<Control*>{};
    bool blocking = !under.empty() && under.back()->pointerFilter() == PointerFilter::Stop;
    // Модальный экран забирает весь указатель: что не в нём, не получает ничего.
    const Node* modal = modalScreen();
    if (modal) {
        std::erase_if(under, [&](const Control* control) {
            return !isInBranch(*control, *modal);
        });
        blocking = true;
    }
    setHovered(under.empty() ? nullptr : under.front());
    if (!under.empty() && !resolve(m_captured)) {
        under.front()->onPointerMove(screenToControl(*under.front(), pointer));
    }

    const Input& state = input.input();
    for (std::size_t i = 0; i < kButtonCount; ++i) {
        const auto button = static_cast<MouseButton>(i);
        if (!state.wasMouseButtonPressed(button)) {
            continue;
        }
        Control* taker = nullptr;
        if (!resolve(m_captured)) {
            for (Control* control : under) {
                if (control->disabled()) {
                    continue;
                }
                if (control->onPointerDown(button, screenToControl(*control, pointer))) {
                    taker = control;
                    break;
                }
            }
        }
        if (taker) {
            m_captured = taker->id();
            m_captureButton = button;
            taker->m_pressed = true;
            taker->onStateChanged();
            input.take(button);
        } else if (blocking) {
            m_blocked[i] = true;
            input.take(button);
        }
        // Щелчок мимо элементов, принимающих фокус, снимает фокус; по ним - ставит.
        // Щелчок мимо модального экрана фокус в нём не трогает.
        if (button == MouseButton::Left && !(modal && under.empty())) {
            Control* focusTarget = nullptr;
            for (Control* control : under) {
                if (control->focusable() && !control->disabled()) {
                    focusTarget = control;
                    break;
                }
            }
            setFocus(focusTarget);
        }
    }

    const float wheel = state.wheelDelta();
    if (wheel != 0.0f && !under.empty()) {
        // Колесо всплывает от верхнего элемента к предкам: ряд списка его не
        // берёт, а прокрутка, в которой он лежит, - берёт.
        bool handled = false;
        for (Node* node = under.front(); node && !handled; node = node->parent()) {
            auto* control = dynamic_cast<Control*>(node);
            if (dynamic_cast<UiCanvas*>(node)) {
                break;
            }
            handled = control && !control->disabled() && control->onWheel(wheel);
        }
        if (handled || blocking) {
            input.takeWheel();
        }
    }
}

void UiInputSystem::handleFocusInput(InputFeeder& input, const InputSettings& settings)
{
    Control* control = focused();
    if (!control) {
        closeOnCancel(input, settings);

        return;
    }
    const Input& state = input.input();
    // Поле ввода забирает клавиатуру целиком: буквы - текст, а не действия игры.
    if (control->wantsText()) {
        if (!state.text().empty()) {
            control->onText(state.text());
        }
        input.takeText();
        for (std::size_t i = 0; i < kKeyNames.size(); ++i) {
            const auto key = static_cast<Key>(i);
            if (state.wasKeyTyped(key)) {
                control->onKey(key);
            }
            input.take(key);
        }
    }
    struct Binding {
        std::string_view action;
        UiAction uiAction;
        std::optional<FocusDirection> direction;
    };
    const Binding bindings[] = {
        {kUiUpAction, UiAction::Up, FocusDirection::Up},
        {kUiDownAction, UiAction::Down, FocusDirection::Down},
        {kUiLeftAction, UiAction::Left, FocusDirection::Left},
        {kUiRightAction, UiAction::Right, FocusDirection::Right},
        {kUiAcceptAction, UiAction::Accept, std::nullopt},
        {kUiCancelAction, UiAction::Cancel, std::nullopt},
    };
    for (const Binding& binding : bindings) {
        if (!state.wasActionPressed(binding.action)) {
            continue;
        }
        // Фокус мог уйти в прошлом действии этого кадра.
        Control* current = focused();
        if (!current) {
            return;
        }
        const bool handled = current->onUiAction(binding.uiAction);
        if (!handled && binding.uiAction == UiAction::Cancel) {
            closeOnCancel(input, settings);
            continue;
        }
        if (!handled && binding.direction) {
            if (Control* next = neighbour(*current, *binding.direction)) {
                setFocus(next);
            }
        }
        // Направления с фокусом - всегда интерфейса: стрелки не водят игрока
        // под открытым меню; подтверждение и отмена - если элемент их взял.
        if (handled || binding.direction) {
            takeAction(input, settings, binding.action);
        }
    }
}

void UiInputSystem::closeOnCancel(InputFeeder& input, const InputSettings& settings)
{
    if (!input.input().wasActionPressed(kUiCancelAction)) {
        return;
    }
    if (UiScreens* screens = topScreens(); screens && screens->pop()) {
        // Отмена закрыла экран: та же клавиша не откроет его снова (Pause).
        takeAction(input, settings, kUiCancelAction);
    }
}

UiScreens* UiInputSystem::topScreens() const
{
    const UiSystem* ui = scene().system<UiSystem>();
    if (!ui) {
        return nullptr;
    }
    const auto canvases = ui->canvases();
    for (auto it = canvases.rbegin(); it != canvases.rend(); ++it) {
        auto* screens = (*it)->activeInHierarchy() ? (*it)->getComponent<UiScreens>() : nullptr;
        if (screens && screens->size() > 0) {
            return screens;
        }
    }

    return nullptr;
}

const Node* UiInputSystem::modalScreen() const
{
    const UiSystem* ui = scene().system<UiSystem>();
    if (!ui) {
        return nullptr;
    }
    const auto canvases = ui->canvases();
    for (auto it = canvases.rbegin(); it != canvases.rend(); ++it) {
        const auto* screens = (*it)->activeInHierarchy() ? (*it)->getComponent<UiScreens>() : nullptr;
        if (const Node* modal = screens ? screens->modalTop() : nullptr) {
            return modal;
        }
    }

    return nullptr;
}

void UiInputSystem::takeAction(InputFeeder& input, const InputSettings& settings, std::string_view action)
{
    const auto found = std::ranges::find(settings.actions, action, &InputAction::name);
    if (found == settings.actions.end()) {
        return;
    }
    for (const InputBinding& binding : found->bindings) {
        const auto control = controlFromName(binding.control);
        if (!control) {
            continue;
        }
        std::visit(
            [&](auto value) {
                using T = decltype(value);
                if constexpr (
                    std::is_same_v<T, Key> || std::is_same_v<T, MouseButton> || std::is_same_v<T, GamepadButton>
                ) {
                    input.take(value);
                }
            },
            *control
        );
    }
}

} // namespace yqlora
