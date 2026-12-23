#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/scene/NodeId.hpp"

namespace yqlora {

class InputContext;

// Экран меню: корень ветки элементов, которую UiScreens открывает поверх
// остальных. Его пометки действуют, пока он открыт: modal - ввод только
// ему, needsCursor - курсор виден, а игрок и камера стоят (свой
// InputContext: Visible, группа UI, blockLower), pausesGame - игровое время
// стоит (интерфейс идёт по настоящему времени).
class YQLORA_API UiScreen final : public Component {
public:
    YQLORA_TYPE(UiScreen, Component)

    bool modal() const
    {
        return m_modal;
    }

    void setModal(bool modal)
    {
        m_modal = modal;
    }

    bool needsCursor() const
    {
        return m_needsCursor;
    }

    void setNeedsCursor(bool needsCursor)
    {
        m_needsCursor = needsCursor;
    }

    bool pausesGame() const
    {
        return m_pausesGame;
    }

    void setPausesGame(bool pausesGame)
    {
        m_pausesGame = pausesGame;
    }

    // Элемент, на который встаёт фокус при открытии; пусто - первый в ветке,
    // что принимает фокус.
    NodeRef firstFocus() const
    {
        return m_firstFocus;
    }

    void setFirstFocus(NodeRef node)
    {
        m_firstFocus = node;
    }

    // Открыт ли экран (лежит в стеке UiScreens).
    bool open() const
    {
        return m_open;
    }

    Event<> onOpened;
    Event<> onClosed;

private:
    friend class UiScreens;

    bool m_modal = false;
    bool m_needsCursor = true;
    bool m_pausesGame = false;
    NodeRef m_firstFocus{};
    bool m_open = false;
    // Откуда пришёл фокус: вернуть его при закрытии.
    NodeId m_returnFocus = 0;
    // Экран сделан из префаба при открытии: при закрытии он уничтожается, а
    // не прячется.
    bool m_instantiated = false;
    InputContext* m_context = nullptr;
};

} // namespace yqlora
