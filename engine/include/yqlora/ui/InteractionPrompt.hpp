#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/Key.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/ui/Control.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace yqlora {

class InputSettings;
class Interactor;
class TextBlock;

// Подсказка взаимодействия на экране: "[E] Открыть" для предмета, который
// выбрал Interactor (interactor; пусто - первый в сцене). Клавиша - из
// нынешней привязки его действия: с подключённым геймпадом - кнопка
// геймпада. Предмет с удержанием (holdTime) получает круг, который
// заполняется долей удержания. Без выбранного предмета подсказки нет.
// Стили "InteractionPrompt" (фон и цвет текста) и "InteractionPrompt.hold"
// (круг).
class YQLORA_API InteractionPrompt final : public Control {
public:
    explicit InteractionPrompt(std::string name = "InteractionPrompt");
    ~InteractionPrompt() override;

    YQLORA_TYPE(InteractionPrompt, Control)

    ComponentRef<Interactor> interactor() const
    {
        return m_interactor;
    }

    void setInteractor(ComponentRef<Interactor> interactor)
    {
        m_interactor = interactor;
    }

    // Что подсказка показывает сейчас; пусто - она скрыта.
    std::string shownText() const;

    // Доля удержания выбранного предмета от 0 до 1; 0 и без удержания.
    float holdProgress() const;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;

private:
    // Interactor, за которым следит подсказка; nullptr - его нет.
    Interactor* source() const;

    ComponentRef<Interactor> m_interactor{};
    std::unique_ptr<TextBlock> m_text;
};

// Текст подсказки: "[клавиша] text" (text уже переведён) для действия action
// по привязкам settings; gamepad - взять кнопку геймпада (подписанную по
// style), а не клавишу. Действие без подходящей привязки - только текст.
YQLORA_API std::string interactionPromptText(
    const InputSettings& settings,
    std::string_view action,
    std::string_view text,
    bool gamepad,
    GamepadStyle style = GamepadStyle::Xbox
);

} // namespace yqlora
