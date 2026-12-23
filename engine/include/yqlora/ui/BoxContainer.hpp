#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/ui/Container.hpp"

#include <cstdint>

namespace yqlora {

// Куда ряд сдвигается, если он короче контейнера и никто не растягивается.
enum class BoxAlignment : std::uint8_t {
    Start,
    Center,
    End,
};

// Ряд детей вдоль одной оси через separation. Свободное место делят
// растягивающиеся дети (expand по оси ряда) по stretchRatio; поперёк ряда
// каждый ребёнок занимает место по своему SizeFit.
class YQLORA_API BoxContainer : public Container {
public:
    YQLORA_TYPE(BoxContainer, Container)

    float separation() const
    {
        return m_separation;
    }

    void setSeparation(float separation);

    BoxAlignment alignment() const
    {
        return m_alignment;
    }

    void setAlignment(BoxAlignment alignment);

protected:
    // vertical - ряд сверху вниз, иначе слева направо.
    BoxContainer(std::string name, bool vertical);

    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;

private:
    bool m_vertical;
    float m_separation = kDefaultSeparation;
    BoxAlignment m_alignment = BoxAlignment::Start;
};

// Дети сверху вниз.
class YQLORA_API VBox final : public BoxContainer {
public:
    explicit VBox(std::string name = "VBox")
        : BoxContainer(std::move(name), true)
    {
    }

    YQLORA_TYPE(VBox, BoxContainer)
};

// Дети слева направо.
class YQLORA_API HBox final : public BoxContainer {
public:
    explicit HBox(std::string name = "HBox")
        : BoxContainer(std::move(name), false)
    {
    }

    YQLORA_TYPE(HBox, BoxContainer)
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::BoxAlignment, "Start", "Center", "End")
