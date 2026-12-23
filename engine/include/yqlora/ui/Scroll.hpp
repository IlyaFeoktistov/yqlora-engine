#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Container.hpp"

namespace yqlora {

// Окно с прокруткой: дети - во весь свой минимальный размер (по оси без
// прокрутки - во всю ширину или высоту окна), сдвинутые на offset и
// обрезанные окном. Колесо прокручивает по вертикали, а если её нет - по
// горизонтали; полосы прокрутки - стиль "Scroll.bar". Минимальный размер
// окна не зависит от содержимого: на то оно и окно.
class YQLORA_API Scroll final : public Container {
public:
    explicit Scroll(std::string name = "Scroll");

    YQLORA_TYPE(Scroll, Container)

    bool horizontal() const
    {
        return m_horizontal;
    }

    bool vertical() const
    {
        return m_vertical;
    }

    void setHorizontal(bool scrolls);
    void setVertical(bool scrolls);

    // Сдвиг содержимого, в пределах от 0 до maxOffset.
    const Vec2& offset() const
    {
        return m_offset;
    }

    // Сдвиг в пределах; изменился - onScrolled.
    void setOffset(const Vec2& offset);

    // Насколько содержимое больше окна после последней раскладки.
    Vec2 maxOffset() const;

    Event<Vec2> onScrolled;

    void drawOverChildren(UiDrawList& list) const override;

protected:
    void layoutChildren() override;
    bool onWheel(float delta) override;

private:
    bool m_horizontal = false;
    bool m_vertical = true;
    Vec2 m_offset{0.0f};
    // Размер содержимого после последней раскладки.
    Vec2 m_content{0.0f};
};

// Шаг прокрутки колесом за одно деление, в единицах холста.
inline constexpr float kScrollWheelStep = 40.0f;

} // namespace yqlora
