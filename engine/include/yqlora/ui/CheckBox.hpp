#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Button.hpp"

namespace yqlora {

// Флажок: переключатель с квадратом и галочкой слева от текста (стили
// "CheckBox" - квадрат, "CheckBox.check" - галочка).
class YQLORA_API CheckBox final : public Button {
public:
    explicit CheckBox(std::string name = "CheckBox");

    YQLORA_TYPE(CheckBox, Button)

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;

    std::string_view stylePart() const override
    {
        return "CheckBox";
    }
};

} // namespace yqlora
