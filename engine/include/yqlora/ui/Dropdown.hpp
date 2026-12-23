#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Control.hpp"

#include <memory>
#include <string>
#include <vector>

namespace yqlora {

class TextBlock;

// Выбор из списка (разрешение, язык, качество): закрытый - как кнопка с
// выбранным пунктом и стрелкой, раскрытый - список под собой поверх всего
// интерфейса. Щелчок по пункту выбирает его, мимо - закрывает список. В
// фокусе: UiAccept раскрывает и выбирает, UiUp и UiDown водят по пунктам,
// UiCancel закрывает. Стили "Dropdown" (как "Button"), "Dropdown.list",
// "Dropdown.item" (Hovered - пункт под указателем или клавишами).
class YQLORA_API Dropdown final : public Control {
public:
    explicit Dropdown(std::string name = "Dropdown");
    ~Dropdown() override;

    YQLORA_TYPE(Dropdown, Control)

    const std::vector<std::string>& items() const
    {
        return m_items;
    }

    void setItems(std::vector<std::string> items);

    // Номер выбранного пункта; -1 - ничего.
    int selected() const
    {
        return m_selected;
    }

    // Из кода - без события.
    void setSelected(int index);

    // Выбранный пункт; пусто, если ничего не выбрано.
    std::string selectedItem() const;

    bool isOpen() const
    {
        return m_open;
    }

    void openList();
    void closeList();

    // Игрок выбрал пункт: его номер.
    Event<int> onSelected;

    void draw(UiDrawList& list) const override;
    void drawOverlay(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    void onPointerUp(MouseButton button, const Vec2& position, bool inside) override;
    bool onUiAction(UiAction action) override;
    bool onPopupPointerDown(MouseButton button, const Vec2& position) override;
    void onPopupPointerMove(const Vec2& position) override;
    void onPopupClosed() override;

private:
    // Высота пункта и прямоугольник раскрытого списка (единицы элемента).
    float itemHeight() const;
    Rect listRect() const;
    // Пункт под точкой списка; -1 - мимо пунктов.
    int itemAt(const Vec2& position) const;
    void choose(int index);
    Vec2 textSize(const std::string& text) const;

    std::vector<std::string> m_items;
    int m_selected = -1;
    bool m_open = false;
    // Подсвеченный пункт раскрытого списка.
    int m_highlight = -1;
    std::unique_ptr<TextBlock> m_text;
};

} // namespace yqlora
