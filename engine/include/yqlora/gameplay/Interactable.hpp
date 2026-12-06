#pragma once

#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"

#include <string>

namespace yqlora {

// Предмет, с которым игрок взаимодействует (Interactor): дверь, рычаг,
// сундук. Нужен коллайдер на его узле или ниже: по нему предмет находят.
// Выключенный компонент не выбирается.
class YQLORA_API Interactable final : public Component {
public:
    YQLORA_TYPE(Interactable, Component)

    // Текст подсказки: ключ перевода или сам текст ("Открыть").
    const std::string& prompt() const
    {
        return m_prompt;
    }

    void setPrompt(const std::string& prompt)
    {
        m_prompt = prompt;
    }

    // 0 - срабатывает от нажатия, иначе действие держат столько секунд.
    float holdTime() const
    {
        return m_holdTime;
    }

    void setHoldTime(float seconds);

    // Срабатывает сразу, мимо удержания; выключенный - ничего.
    void interact(NodeRef interactor);

    bool isFocused() const
    {
        return m_focused;
    }

    // Interactor выбрал предмет или перестал; progress удержания от 0 до 1.
    // Зовёт Interactor, событие приходит только при смене.
    void setFocused(bool focused);
    void setHoldProgress(float progress);

    float holdProgress() const
    {
        return m_holdProgress;
    }

    // Кто взаимодействовал.
    Event<NodeRef> onInteract;
    Event<> onFocused;
    Event<> onUnfocused;
    Event<float> onHoldProgress;

protected:
    void onDisable() override;

private:
    std::string m_prompt;
    float m_holdTime = 0.0f;
    bool m_focused = false;
    float m_holdProgress = 0.0f;
};

} // namespace yqlora
