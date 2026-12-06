#pragma once

#include "yqlora/input/Cursor.hpp"
#include "yqlora/scene/Component.hpp"

#include <string>
#include <vector>

namespace yqlora {

// Состояние игры со своими нуждами ввода: игрок, меню паузы, диалог,
// транспорт. Пока компонент включён и его узел в сцене, он в стеке
// контекстов. Верхний контекст решает, каким быть курсору; работают только
// действия групп, которые пускают контексты от верхнего вниз до первого с
// blockLower. Сцена без контекстов пускает все действия, курсор виден.
//
// По умолчанию - контекст игрока: курсор захвачен, работают ходьба и обзор.
class YQLORA_API InputContext final : public Component {
public:
    YQLORA_TYPE(InputContext, Component)

    InputContext();

    // Больший выше; из равных выше тот, что включён позже.
    int priority() const
    {
        return m_priority;
    }

    void setPriority(int priority)
    {
        m_priority = priority;
    }

    CursorMode cursor() const
    {
        return m_cursor;
    }

    void setCursor(CursorMode cursor)
    {
        m_cursor = cursor;
    }

    // Имя действия; если задано, контекст просит cursor, только пока это
    // действие зажато, а иначе Visible (камера крутится, пока зажата правая
    // кнопка). Оно читается до заглушения: оно нужно самому контексту.
    const std::string& cursorHoldAction() const
    {
        return m_cursorHoldAction;
    }

    void setCursorHoldAction(const std::string& action)
    {
        m_cursorHoldAction = action;
    }

    // Группы действий (InputAction::group), которые этот контекст пускает.
    const std::vector<std::string>& groups() const
    {
        return m_groups;
    }

    void setGroups(const std::vector<std::string>& groups)
    {
        m_groups = groups;
    }

    // Контексты ниже этого ничего не добавляют: меню останавливает игрока.
    bool blockLower() const
    {
        return m_blockLower;
    }

    void setBlockLower(bool blockLower)
    {
        m_blockLower = blockLower;
    }

protected:
    void onEnable() override;
    void onDisable() override;

private:
    int m_priority = 0;
    CursorMode m_cursor = CursorMode::Locked;
    std::string m_cursorHoldAction;
    std::vector<std::string> m_groups;
    bool m_blockLower = false;
};

} // namespace yqlora
