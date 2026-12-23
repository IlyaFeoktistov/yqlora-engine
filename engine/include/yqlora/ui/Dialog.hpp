#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Control.hpp"

#include <memory>
#include <string>
#include <vector>

namespace yqlora {

class TextBlock;

// Сторона нового диалога по умолчанию, в единицах холста.
inline constexpr Vec2 kDefaultDialogSize{480.0f, 220.0f};

// Модальное окно с заголовком, текстом и рядом кнопок внизу: "Выйти из
// игры?" - "Да", "Нет". show() открывает его экраном UiScreens своего
// холста, модальным; кнопка закрывает его и сообщает свой номер в
// onClosed, UiCancel - номер -1. Кнопками водят UiLeft и UiRight. Стили
// "Dialog", "Dialog.title", "Button" для кнопок.
class YQLORA_API Dialog final : public Control {
public:
    explicit Dialog(std::string name = "Dialog");
    ~Dialog() override;

    YQLORA_TYPE(Dialog, Control)

    const std::string& title() const
    {
        return m_title;
    }

    void setTitle(std::string title);

    const std::string& text() const
    {
        return m_text;
    }

    void setText(std::string text);

    const std::vector<std::string>& buttons() const
    {
        return m_buttons;
    }

    void setButtons(std::vector<std::string> buttons);

    // Открывает диалог экраном UiScreens холста; false, если на холсте нет UiScreens.
    bool show();

    // Закрывает диалог, будто нажата кнопка index (-1 - отмена).
    void close(int index);

    Event<int> onClosed;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    void onPointerUp(MouseButton button, const Vec2& position, bool inside) override;
    void onPointerMove(const Vec2& position) override;
    bool onUiAction(UiAction action) override;

private:
    struct Parts;
    // Где заголовок, текст и кнопки в нынешнем прямоугольнике.
    Parts parts() const;
    int buttonAt(const Vec2& position) const;

    std::string m_title;
    std::string m_text;
    std::vector<std::string> m_buttons{"OK"};
    // Кнопка под фокусом клавиш, под указателем и зажатая.
    int m_selected = 0;
    int m_hoveredButton = -1;
    int m_pressedButton = -1;
    std::unique_ptr<TextBlock> m_titleBlock;
    std::unique_ptr<TextBlock> m_textBlock;
    mutable std::vector<std::unique_ptr<TextBlock>> m_buttonBlocks;
};

} // namespace yqlora
