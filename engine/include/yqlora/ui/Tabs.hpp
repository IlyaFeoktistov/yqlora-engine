#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Container.hpp"

#include <memory>
#include <vector>

namespace yqlora {

class TextBlock;

// Вкладки: дети - страницы, их имена - заголовки в полосе сверху. Видна
// только текущая страница (остальные выключены), под полосой во весь
// остаток. Щелчок по заголовку открывает вкладку, в фокусе - UiLeft и
// UiRight. Стили "Tabs.bar", "Tabs.tab" (Pressed - текущая вкладка,
// Hovered - под указателем).
class YQLORA_API Tabs final : public Container {
public:
    explicit Tabs(std::string name = "Tabs");
    ~Tabs() override;

    YQLORA_TYPE(Tabs, Container)

    int current() const
    {
        return m_current;
    }

    // Из кода - без события; номер в пределах страниц.
    void setCurrent(int index);

    Event<int> onTabChanged;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    void onPointerMove(const Vec2& position) override;
    bool onUiAction(UiAction action) override;

private:
    // Страницы - все дети-элементы, и выключенные тоже.
    std::vector<Control*> pages() const;
    float barHeight() const;
    // Прямоугольники заголовков по порядку страниц.
    std::vector<Rect> tabRects() const;
    void show(int index, bool notify);

    int m_current = 0;
    int m_hoveredTab = -1;
    mutable std::vector<std::unique_ptr<TextBlock>> m_titles;
};

} // namespace yqlora
