#include "yqlora/ui/CheckBox.hpp"

#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Квадрат флажка - в кегль темы, текст - через промежуток в половину кегля.
constexpr float kCheckGap = 0.5f;

} // namespace

CheckBox::CheckBox(std::string name)
    : Button(std::move(name))
{
    setToggleMode(true);
}

Vec2 CheckBox::contentMinimumSize() const
{
    const float box = theme().fontSize;
    const Vec2 text = textSize();

    return {box + (text.x > 0.0f ? box * kCheckGap + text.x : 0.0f), std::max(box, text.y)};
}

void CheckBox::draw(UiDrawList& list) const
{
    const UiStyle& style = theme().style(stylePart(), stateOf(*this));
    const float side = theme().fontSize;
    const Rect box{{rect().position.x, rect().center().y - side * kHalf}, Vec2(side)};
    drawStyle(list, *this, box, style);
    if (toggled()) {
        drawStyle(list, *this, box, theme().style("CheckBox.check", stateOf(*this)));
    }
    const float textLeft = box.max().x + side * kCheckGap;
    drawLabel(
        list,
        {{textLeft, rect().position.y}, {rect().max().x - textLeft, rect().size.y}},
        style.textColor,
        false
    );
}

} // namespace yqlora
