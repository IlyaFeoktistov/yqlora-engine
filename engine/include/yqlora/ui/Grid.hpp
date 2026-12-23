#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Container.hpp"

namespace yqlora {

// Таблица: дети по строкам слева направо, columns в строке. Столбец шириной
// с самого широкого ребёнка в нём, строка - с самого высокого. Свободное
// место поровну делят столбцы (строки), где кто-то растягивается по ширине
// (высоте).
class YQLORA_API Grid final : public Container {
public:
    explicit Grid(std::string name = "Grid")
        : Container(std::move(name))
    {
    }

    YQLORA_TYPE(Grid, Container)

    int columns() const
    {
        return m_columns;
    }

    // Не меньше одного.
    void setColumns(int columns);

    // Расстояние между столбцами (x) и между строками (y).
    const Vec2& separation() const
    {
        return m_separation;
    }

    void setSeparation(const Vec2& separation);

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;

private:
    int m_columns = 2;
    Vec2 m_separation{kDefaultSeparation};
};

} // namespace yqlora
