#include "yqlora/ui/InteractionPrompt.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/gameplay/Interactable.hpp"
#include "yqlora/gameplay/Interactor.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/input/InputControl.hpp"
#include "yqlora/input/InputSettings.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace yqlora {

namespace {

using math::kHalf;
// Круг удержания: точки по окружности диаметром в кегль темы.
constexpr int kHoldDots = 24;
constexpr float kHoldDotShare = 0.14f;
constexpr float kHoldGapShare = 0.4f;
constexpr float kFullTurn = 2.0f * std::numbers::pi_v<float>;

} // namespace

std::string interactionPromptText(
    const InputSettings& settings,
    std::string_view action,
    std::string_view text,
    bool gamepad,
    GamepadStyle style
)
{
    const auto found = std::ranges::find(settings.actions, action, &InputAction::name);
    if (found == settings.actions.end()) {
        return std::string(text);
    }
    for (const InputBinding& binding : found->bindings) {
        const auto control = controlFromName(binding.control);
        if (control && isGamepadControl(*control) == gamepad) {
            return "[" + controlLabel(binding.control, style) + "] " + std::string(text);
        }
    }

    return std::string(text);
}

InteractionPrompt::InteractionPrompt(std::string name)
    : Control(std::move(name))
    , m_text(std::make_unique<TextBlock>())
{
}

InteractionPrompt::~InteractionPrompt() = default;

Interactor* InteractionPrompt::source() const
{
    Scene* owner = scene();
    if (!owner) {
        return nullptr;
    }
    if (m_interactor.node != 0) {
        return owner->find(m_interactor);
    }
    for (Interactor* interactor : owner->components<Interactor>()) {
        return interactor;
    }

    return nullptr;
}

std::string InteractionPrompt::shownText() const
{
    Interactor* interactor = source();
    Node* item = interactor ? scene()->find(interactor->current()) : nullptr;
    const Interactable* target = item ? interactableOf(*item) : nullptr;
    if (!target) {
        return {};
    }
    const EngineServices& services = scene()->services();

    return interactionPromptText(
        services.inputBindings().actions(),
        interactor->interactAction(),
        services.language().translate(target->prompt()),
        services.input().gamepadConnected(),
        services.input().gamepadStyle()
    );
}

float InteractionPrompt::holdProgress() const
{
    Interactor* interactor = source();
    Node* item = interactor ? scene()->find(interactor->current()) : nullptr;
    const Interactable* target = item ? interactableOf(*item) : nullptr;

    return target && target->holdTime() > 0.0f ? target->holdProgress() : 0.0f;
}

Vec2 InteractionPrompt::contentMinimumSize() const
{
    const UiTheme& look = theme();
    const TextLayout* layout = m_text->layout(*this, themedText(look, shownText(), Vec4(1.0f)));
    const UiStyle& style = look.style("InteractionPrompt", UiState::Normal);
    const Vec2 text = layout ? layout->size : Vec2(0.0f);
    const float hold = look.fontSize * (1.0f + kHoldGapShare);

    return text + Vec2(hold + style.padding.x + style.padding.z, style.padding.y + style.padding.w);
}

void InteractionPrompt::draw(UiDrawList& list) const
{
    const std::string text = shownText();
    if (text.empty()) {
        return;
    }
    const UiTheme& look = theme();
    const UiStyle& style = look.style("InteractionPrompt", UiState::Normal);
    drawStyle(list, *this, rect(), style);
    const Rect content = contentRect(rect(), style);
    const float side = look.fontSize;
    const float textLeft = content.position.x + side * (1.0f + kHoldGapShare);
    if (const TextLayout* layout = m_text->layout(*this, themedText(look, text, style.textColor))) {
        drawText(
            list,
            *this,
            *layout,
            {{textLeft, content.position.y}, {content.max().x - textLeft, content.size.y}},
            Vec2(0.0f, kHalf)
        );
    }
    // Круг удержания: точки по окружности, первые - заполненные.
    if (Interactor* interactor = source()) {
        Node* item = scene()->find(interactor->current());
        const Interactable* target = item ? interactableOf(*item) : nullptr;
        if (!target || target->holdTime() <= 0.0f) {
            return;
        }
        const UiStyle& hold = look.style("InteractionPrompt.hold", UiState::Normal);
        const Vec2 center(content.position.x + side * kHalf, content.center().y);
        const float dot = side * kHoldDotShare;
        const int filled = static_cast<int>(std::round(holdProgress() * kHoldDots));
        for (int i = 0; i < kHoldDots; ++i) {
            const float angle = kFullTurn * static_cast<float>(i) / kHoldDots;
            const Vec2 at = center + Vec2(std::sin(angle), -std::cos(angle)) * (side * kHalf - dot);
            const Vec4 color = i < filled ? hold.color : hold.borderColor;
            list.addBox({at - Vec2(dot * kHalf), Vec2(dot)}, color, {.cornerRadius = dot});
        }
    }
}

} // namespace yqlora
