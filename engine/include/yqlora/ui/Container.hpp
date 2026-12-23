#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Control.hpp"

namespace yqlora {

// Элемент, который сам расставляет своих детей и задаёт им прямоугольники:
// якоря и отступы детей не действуют, действуют их флаги размера. Его
// минимальный размер - то, что нужно детям.
class YQLORA_API Container : public Control {
public:
    YQLORA_TYPE(Container, Control)

protected:
    // Сам по себе ничего не расставляет: только наследники.
    explicit Container(std::string name)
        : Control(std::move(name))
    {
    }
};

// Расстояние между соседями в контейнерах по умолчанию, в единицах холста.
inline constexpr float kDefaultSeparation = 4.0f;

} // namespace yqlora
