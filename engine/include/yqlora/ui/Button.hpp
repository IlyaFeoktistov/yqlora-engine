#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <memory>
#include <string>

namespace yqlora {

class TextBlock;
struct UiStyle;

// Кнопка с текстом: срабатывает, когда её отпускают над ней после нажатия,
// и от UiAccept, пока она в фокусе. В режиме переключателя (toggleMode) она
// остаётся нажатой до следующего срабатывания. Вид - стиль "Button" темы по
// состоянию; включённый переключатель - как нажатая.
class YQLORA_API Button : public Control {
public:
    explicit Button(std::string name = "Button");
    ~Button() override;

    YQLORA_TYPE(Button, Control)

    const std::string& text() const
    {
        return m_text;
    }

    void setText(std::string text);

    // text - ключ перевода текстов игры (см. Label::translate).
    bool translate() const
    {
        return m_translate;
    }

    void setTranslate(bool translate);

    // Текст, как его видит игрок: переведённый, если translate.
    std::string shownText() const;

    // Значок слева от текста (или посередине без текста), размером в кегль
    // темы, окрашенный цветом текста стиля; пусто - без значка.
    Ref<TextureAsset> icon() const
    {
        return m_icon;
    }

    void setIcon(Ref<TextureAsset> icon)
    {
        m_icon = icon;
        invalidateLayout();
    }

    bool toggleMode() const
    {
        return m_toggleMode;
    }

    void setToggleMode(bool toggleMode)
    {
        m_toggleMode = toggleMode;
    }

    // Включён ли переключатель. Из кода - без событий: их шлёт только press.
    bool toggled() const
    {
        return m_toggled;
    }

    void setToggled(bool toggled);

    // Срабатывает как от щелчка: переключатель меняет состояние, затем
    // onToggled и onPressed. Выключенная кнопка не срабатывает.
    void press();

    Event<> onPressed;
    Event<bool> onToggled;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    void onPointerUp(MouseButton button, const Vec2& position, bool inside) override;
    bool onUiAction(UiAction action) override;

    // Имя части темы и состояние, которым рисуется кнопка.
    virtual std::string_view stylePart() const
    {
        return "Button";
    }

    const UiStyle& currentStyle() const;
    // Размер текста кнопки шрифтом темы.
    Vec2 textSize() const;
    // Рисует текст в rect: выровненный по середине или от левого края.
    void drawLabel(UiDrawList& list, const Rect& rect, const Vec4& color, bool centered) const;

private:
    std::string m_text;
    Ref<TextureAsset> m_icon{};
    bool m_translate = false;
    bool m_toggleMode = false;
    bool m_toggled = false;
    std::unique_ptr<TextBlock> m_label;
};

} // namespace yqlora
