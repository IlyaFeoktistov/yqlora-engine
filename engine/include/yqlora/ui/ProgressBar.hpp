#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/ui/Control.hpp"

namespace yqlora {

// Полоса заполнения: доля value между minValue и maxValue. Стили
// "ProgressBar.track" и "ProgressBar.fill".
class YQLORA_API ProgressBar : public Control {
public:
    explicit ProgressBar(std::string name = "ProgressBar")
        : Control(std::move(name))
    {
    }

    YQLORA_TYPE(ProgressBar, Control)

    float value() const
    {
        return m_value;
    }

    void setValue(float value)
    {
        m_value = value;
    }

    float minValue() const
    {
        return m_min;
    }

    float maxValue() const
    {
        return m_max;
    }

    void setMinValue(float value)
    {
        m_min = value;
    }

    void setMaxValue(float value)
    {
        m_max = value;
    }

    // Заполненная доля от 0 до 1.
    float fraction() const;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;

private:
    float m_value = 0.0f;
    float m_min = 0.0f;
    float m_max = 1.0f;
};

} // namespace yqlora
