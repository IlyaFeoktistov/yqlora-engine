#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/scene/Event.hpp"
#include "yqlora/ui/Control.hpp"

namespace yqlora {

// Ползунок: значение от minValue до maxValue с шагом step (0 - без шага).
// Тянется мышью, двигается UiLeft и UiRight в фокусе (шагом или двадцатой
// частью диапазона). Стили "Slider.track", "Slider.fill", "Slider.knob".
class YQLORA_API Slider : public Control {
public:
    explicit Slider(std::string name = "Slider");

    YQLORA_TYPE(Slider, Control)

    float value() const
    {
        return m_value;
    }

    // Значение в пределах и по шагу; изменилось - onValueChanged.
    void setValue(float value);

    float minValue() const
    {
        return m_min;
    }

    float maxValue() const
    {
        return m_max;
    }

    void setMinValue(float value);
    void setMaxValue(float value);

    float step() const
    {
        return m_step;
    }

    void setStep(float step);

    Event<float> onValueChanged;

    void draw(UiDrawList& list) const override;

protected:
    Vec2 contentMinimumSize() const override;
    bool onPointerDown(MouseButton button, const Vec2& position) override;
    void onPointerMove(const Vec2& position) override;
    bool onUiAction(UiAction action) override;

private:
    // Доля пути от minValue до maxValue.
    float fraction() const;
    // Значение под точкой position (единицы холста).
    float valueAt(const Vec2& position) const;
    // Отрезок, по которому ходит середина ручки.
    float travelStart() const;
    float travelLength() const;

    float m_value = 0.0f;
    float m_min = 0.0f;
    float m_max = 1.0f;
    float m_step = 0.0f;
};

} // namespace yqlora
