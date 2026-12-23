#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Control.hpp"

#include <cstddef>
#include <memory>
#include <string>

namespace yqlora {

class TextBlock;

// Поле ввода одной строки. В фокусе забирает клавиатуру: текст с раскладкой
// и IME, Backspace и Delete, стрелки, Home и End двигают каретку, Enter -
// onSubmitted. Щелчок ставит каретку к ближайшему символу. Длинный текст
// сдвигается, чтобы каретка была видна. Стили "LineEdit",
// "LineEdit.placeholder" (подсказка в пустом поле) и "LineEdit.caret".
class YQLORA_API LineEdit : public Control {
public:
    explicit LineEdit(std::string name = "LineEdit");
    ~LineEdit() override;

    YQLORA_TYPE(LineEdit, Control)

    const std::string& text() const
    {
        return m_text;
    }

    // Из кода - без события onTextChanged; каретка уходит в конец.
    void setText(std::string text);

    const std::string& placeholder() const
    {
        return m_placeholder;
    }

    void setPlaceholder(std::string placeholder)
    {
        m_placeholder = std::move(placeholder);
    }

    // Предел длины в символах; 0 - без предела.
    int maxLength() const
    {
        return m_maxLength;
    }

    void setMaxLength(int length)
    {
        m_maxLength = std::max(length, 0);
    }

    // Каретка: байт текста, перед которым она стоит.
    std::size_t caret() const
    {
        return m_caret;
    }

    Event<std::string> onTextChanged;
    Event<std::string> onSubmitted;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    bool wantsText() const override
    {
        return true;
    }

    void onText(std::string_view text) override;
    void onKey(Key key) override;

private:
    struct Layout;
    // Разложенный текст в шрифте темы и где он стоит в поле.
    Layout textLayout() const;
    // Сдвиг текста влево, при котором каретка видна в поле.
    void scrollToCaret() const;
    void changed();

    std::string m_text;
    std::string m_placeholder;
    int m_maxLength = 0;
    std::size_t m_caret = 0;
    mutable float m_scroll = 0.0f;
    std::unique_ptr<TextBlock> m_block;
};

// Байт после символа, с которого начинается байт at (UTF-8); конец - он же.
YQLORA_API std::size_t nextCharacter(std::string_view text, std::size_t at);
// Байт символа перед at; начало - 0.
YQLORA_API std::size_t previousCharacter(std::string_view text, std::size_t at);
// Число символов в text.
YQLORA_API std::size_t characterCount(std::string_view text);

} // namespace yqlora
