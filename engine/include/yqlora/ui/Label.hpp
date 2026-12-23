#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/ui/Control.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace yqlora {

class TextBlock;
struct TextLayout;

enum class TextAlign : std::uint8_t {
    Left,
    Center,
    Right,
};

enum class TextVerticalAlign : std::uint8_t {
    Top,
    Center,
    Bottom,
};

// Кегль новой надписи в единицах холста.
inline constexpr float kDefaultFontSize = 32.0f;

// Надпись: текст шрифтом font (символы, которых в нём нет, - из его
// запасных) кеглем fontSize, выровненный в прямоугольнике элемента.
// Минимальный размер - размер текста; с переносом - высота текста при
// нынешней ширине, а ширина любая.
class YQLORA_API Label : public Control {
public:
    explicit Label(std::string name = "Label");
    ~Label() override;

    YQLORA_TYPE(Label, Control)

    // С richText - с тегами [color=#RRGGBB] и [size=N]; с translate - ключ
    // перевода, а показывается перевод на текущем языке.
    const std::string& text() const
    {
        return m_text;
    }

    void setText(std::string text);

    ResourceRef font() const
    {
        return m_font;
    }

    void setFont(ResourceRef font);

    float fontSize() const
    {
        return m_fontSize;
    }

    void setFontSize(float size);

    // sRGB; теги цвета его переопределяют.
    const Vec4& color() const
    {
        return m_color;
    }

    void setColor(const Vec4& color)
    {
        m_color = color;
    }

    TextAlign align() const
    {
        return m_align;
    }

    void setAlign(TextAlign align)
    {
        m_align = align;
    }

    TextVerticalAlign verticalAlign() const
    {
        return m_verticalAlign;
    }

    void setVerticalAlign(TextVerticalAlign align)
    {
        m_verticalAlign = align;
    }

    // Строки рвутся по ширине элемента.
    bool wrap() const
    {
        return m_wrap;
    }

    void setWrap(bool wrap);

    bool richText() const
    {
        return m_richText;
    }

    void setRichText(bool richText);

    bool translate() const
    {
        return m_translate;
    }

    void setTranslate(bool translate);

    // Что показывается: перевод text при translate, иначе сам text (с тегами).
    std::string shownText() const;

    // Размер текста после последней раскладки, в единицах холста.
    Vec2 textSize() const;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;

private:
    // Разложенный текст для ширины переноса width (0 - без переноса):
    // прежний, если с тех пор ничего не менялось.
    const TextLayout* textLayout(float width) const;

    std::string m_text;
    ResourceRef m_font{builtin::kDefaultFont};
    float m_fontSize = kDefaultFontSize;
    Vec4 m_color{1.0f};
    TextAlign m_align = TextAlign::Left;
    TextVerticalAlign m_verticalAlign = TextVerticalAlign::Top;
    bool m_wrap = false;
    bool m_richText = true;
    bool m_translate = false;

    // Разложенный текст; внутренний тип движка, поэтому по указателю.
    std::unique_ptr<TextBlock> m_block;
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::TextAlign, "Left", "Center", "Right")
YQLORA_ENUM_NAMES(yqlora::TextVerticalAlign, "Top", "Center", "Bottom")
