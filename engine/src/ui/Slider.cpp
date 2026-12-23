#include "yqlora/ui/Slider.hpp"

#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Ручка и дорожка - в долях кегля темы: ползунок одного роста с текстом.
constexpr float kKnobShare = 0.8f;
constexpr float kTrackShare = 0.25f;
constexpr float kMinWidthInKnobs = 5.0f;
// Без шага клавиши сдвигают на эту долю диапазона.
constexpr float kKeyFraction = 0.05f;

} // namespace

Slider::Slider(std::string name)
    : Control(std::move(name))
{
    setPointerFilter(PointerFilter::Stop);
    setFocusable(true);
}

void Slider::setValue(float value)
{
    float result = std::clamp(value, m_min, m_max);
    if (m_step > 0.0f) {
        result = std::clamp(m_min + std::round((result - m_min) / m_step) * m_step, m_min, m_max);
    }
    if (result != m_value) {
        m_value = result;
        onValueChanged.emit(m_value);
    }
}

void Slider::setMinValue(float value)
{
    m_min = value;
    m_max = std::max(m_max, m_min);
    m_value = std::clamp(m_value, m_min, m_max);
}

void Slider::setMaxValue(float value)
{
    m_max = std::max(value, m_min);
    m_value = std::clamp(m_value, m_min, m_max);
}

void Slider::setStep(float step)
{
    m_step = std::max(step, 0.0f);
}

float Slider::fraction() const
{
    return m_max > m_min ? (m_value - m_min) / (m_max - m_min) : 0.0f;
}

float Slider::travelStart() const
{
    return rect().position.x + theme().fontSize * kKnobShare * kHalf;
}

float Slider::travelLength() const
{
    return std::max(rect().size.x - theme().fontSize * kKnobShare, 0.0f);
}

float Slider::valueAt(const Vec2& position) const
{
    const float length = travelLength();
    const float share = length > 0.0f ? std::clamp((position.x - travelStart()) / length, 0.0f, 1.0f) : 0.0f;

    return m_min + share * (m_max - m_min);
}

Vec2 Slider::contentMinimumSize() const
{
    const float knob = theme().fontSize * kKnobShare;

    return {knob * kMinWidthInKnobs, knob};
}

void Slider::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    const UiState state = stateOf(*this);
    const float knob = look.fontSize * kKnobShare;
    const float track = look.fontSize * kTrackShare;
    const float middle = rect().center().y;
    const Rect trackRect{{rect().position.x, middle - track * kHalf}, {rect().size.x, track}};
    drawStyle(list, *this, trackRect, look.style("Slider.track", state));
    const float knobCenter = travelStart() + travelLength() * fraction();
    drawStyle(
        list,
        *this,
        {trackRect.position, {knobCenter - trackRect.position.x, track}},
        look.style("Slider.fill", state)
    );
    drawStyle(
        list,
        *this,
        {{knobCenter - knob * kHalf, middle - knob * kHalf}, Vec2(knob)},
        look.style("Slider.knob", state)
    );
}

bool Slider::onPointerDown(MouseButton button, const Vec2& position)
{
    if (button != MouseButton::Left) {
        return false;
    }
    setValue(valueAt(position));

    return true;
}

void Slider::onPointerMove(const Vec2& position)
{
    if (pressed()) {
        setValue(valueAt(position));
    }
}

bool Slider::onUiAction(UiAction action)
{
    if (action != UiAction::Left && action != UiAction::Right) {
        return false;
    }
    const float delta = m_step > 0.0f ? m_step : (m_max - m_min) * kKeyFraction;
    setValue(m_value + (action == UiAction::Right ? delta : -delta));

    return true;
}

} // namespace yqlora
