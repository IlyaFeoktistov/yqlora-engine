#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstddef>
#include <vector>

namespace yqlora {

class FontCache;
class GeneralSettings;
class ResourceCache;
class UiDrawList;

// Заставка движка длится столько вместе с появлением и исчезновением.
inline constexpr float kEngineSplashSeconds = 2.0f;
// Раньше этого от начала заставки нажатие её не пропускает: игрок успевает
// её увидеть.
inline constexpr float kSplashSkipAfterSeconds = 1.0f;
// Появление и исчезновение каждой заставки.
inline constexpr float kSplashFadeSeconds = 0.4f;

// Одна заставка: логотип движка (picture == 0) или картинка игры.
struct SplashItem {
    ResourceId picture = 0;
    float seconds = kEngineSplashSeconds;

    bool operator==(const SplashItem&) const = default;
};

// Заставки собранной игры по порядку: движка, если она включена в General,
// потом свои заставки игры. Пусто - игра сразу начинается со сцены.
YQLORA_API std::vector<SplashItem> splashItems(const GeneralSettings& general);

// Ход заставок: какая показана и насколько видна. Каждая появляется,
// держится и исчезает; нажатие после первой секунды начинает исчезновение
// сразу. Последняя не исчезает, пока стартовая сцена не прочитана.
class YQLORA_API SplashSequence {
public:
    explicit SplashSequence(std::vector<SplashItem> items);

    // Время вперёд на seconds. skip - игрок что-то нажал в этом кадре;
    // loaded - стартовая сцена прочитана.
    void advance(float seconds, bool skip, bool loaded);

    bool finished() const
    {
        return m_index >= m_items.size();
    }

    // Показанная заставка; nullptr - все кончились.
    const SplashItem* current() const
    {
        return finished() ? nullptr : &m_items[m_index];
    }

    // Секунды от начала показанной заставки.
    float time() const
    {
        return m_time;
    }

    // Насколько видна показанная заставка, от 0 до 1.
    float opacity() const;

private:
    bool isLast() const
    {
        return m_index + 1 == m_items.size();
    }

    std::vector<SplashItem> m_items;
    std::size_t m_index = 0;
    float m_time = 0.0f;
    // Нажали после первой секунды: исчезает, как только может.
    bool m_skipped = false;
    // Когда началось исчезновение и с какой видимости; меньше нуля - не началось.
    float m_fadeOutStart = -1.0f;
    float m_fadeOutFrom = 1.0f;
};

// Рисует показанную заставку sequence на экран screen пикселей: тёмный фон
// во весь экран и поверх него логотип с надписью или картинку, вписанную в
// экран с её пропорциями.
YQLORA_API void drawSplash(
    const SplashSequence& sequence,
    const Vec2& screen,
    FontCache& fonts,
    ResourceCache& resources,
    UiDrawList& list
);

} // namespace yqlora
