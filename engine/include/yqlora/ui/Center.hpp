#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Container.hpp"

namespace yqlora {

// Дети своего минимального размера посередине, друг поверх друга.
class YQLORA_API Center final : public Container {
public:
    explicit Center(std::string name = "Center")
        : Container(std::move(name))
    {
    }

    YQLORA_TYPE(Center, Container)

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;
};

} // namespace yqlora
