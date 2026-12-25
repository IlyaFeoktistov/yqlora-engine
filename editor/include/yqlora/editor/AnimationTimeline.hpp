#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/editor/AnimationEditing.hpp"

#include <span>
#include <vector>

namespace yqlora::editor {

// Масштаб шкалы времени по умолчанию и его пределы, пикселей на секунду.
inline constexpr float kDefaultPixelsPerSecond = 200.0f;
inline constexpr float kMinPixelsPerSecond = 10.0f;
inline constexpr float kMaxPixelsPerSecond = 5000.0f;
// Подписи делений не ближе этого друг к другу, пиксели.
inline constexpr float kMinTickSpacing = 60.0f;

// Шкала времени панели "Анимация" без ImGui: где на ней время, масштаб
// колесом к курсору, прокрутка и шаг делений.
struct TimelineView {
    float pixelsPerSecond = kDefaultPixelsPerSecond;
    // Время у левого края, секунды; не меньше 0.
    float scroll = 0.0f;

    float timeToX(float time) const
    {
        return (time - scroll) * pixelsPerSecond;
    }

    float xToTime(float x) const
    {
        return scroll + x / pixelsPerSecond;
    }

    // Масштаб в factor раз, время под x остаётся под ним.
    void zoomAt(float x, float factor);
    // Сдвиг на pixels вправо (содержимое уходит влево).
    void scrollBy(float pixels);
    // Шаг делений (1, 2 и 5 на степень 10 секунд), чтобы подписи были не
    // ближе minSpacing пикселей.
    float tickStep(float minSpacing = kMinTickSpacing) const;
};

// Ключи дорожек из rows (номера дорожек по строкам панели) с номерами строк
// first..last и временем from..to: выделение рамкой.
std::vector<KeyRef> keysInBox(
    const AnimationData& animation,
    std::span<const std::size_t> rows,
    std::size_t first,
    std::size_t last,
    float from,
    float to
);

} // namespace yqlora::editor
