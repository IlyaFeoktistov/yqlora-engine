#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Container.hpp"

namespace yqlora {

// Отступ внутрь от своих краёв: дети занимают оставшееся место по своему
// SizeFit, друг поверх друга.
class YQLORA_API Margin final : public Container {
public:
    explicit Margin(std::string name = "Margin")
        : Container(std::move(name))
    {
    }

    YQLORA_TYPE(Margin, Container)

    // Отступы слева и сверху.
    const Vec2& marginMin() const
    {
        return m_marginMin;
    }

    // Отступы справа и снизу.
    const Vec2& marginMax() const
    {
        return m_marginMax;
    }

    void setMarginMin(const Vec2& margin);
    void setMarginMax(const Vec2& margin);

protected:
    Vec2 contentMinimumSize() const override;
    void layoutChildren() override;

private:
    Vec2 m_marginMin{0.0f};
    Vec2 m_marginMax{0.0f};
};

} // namespace yqlora
