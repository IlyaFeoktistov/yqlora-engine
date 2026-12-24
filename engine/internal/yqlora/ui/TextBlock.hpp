#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/text/TextLayout.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace yqlora {

class FontCache;
class Node;
class UiDrawList;
struct UiTheme;

// Что раскладывается: текст (с тегами при richText), шрифт, кегль, цвет и
// ширина переноса (0 - без переноса).
struct TextRequest {
    std::string text;
    ResourceId font = 0;
    float size = 0.0f;
    Vec4 color{1.0f};
    float wrapWidth = 0.0f;
    bool richText = false;

    bool operator==(const TextRequest&) const = default;
};

// Одна строка text без тегов шрифтом и кеглем темы theme, цветом color.
YQLORA_API TextRequest themedText(const UiTheme& theme, std::string text, const Vec4& color);

// Текст элемента, разложенный один раз и заново, только когда меняется
// запрос или шрифты его цепочки (файл шрифта перезагрузили).
class YQLORA_API TextBlock {
public:
    // Разложенный текст для request в сцене узла node; nullptr вне сцены.
    const TextLayout* layout(const Node& node, const TextRequest& request);

    // Размер после последней раскладки.
    Vec2 size() const
    {
        return m_layout.size;
    }

    // Ширина переноса последней раскладки.
    float wrapWidth() const
    {
        return m_request.wrapWidth;
    }

private:
    TextRequest m_request;
    std::vector<std::uint64_t> m_faces;
    bool m_valid = false;
    TextLayout m_layout;
};

// Рисует layout в rect, выравнивая строки поперёк долей align.x (0 - слева,
// 1 - справа) и весь текст сверху вниз долей align.y. Глифы берутся из
// атласа шрифтов сцены узла node.
YQLORA_API void drawText(
    UiDrawList& list,
    const Node& node,
    const TextLayout& layout,
    const Rect& rect,
    const Vec2& align
);

// То же с глифами из атласа fonts: текст вне сцены.
YQLORA_API void drawText(
    UiDrawList& list,
    FontCache& fonts,
    const TextLayout& layout,
    const Rect& rect,
    const Vec2& align
);

// Текст игры по ключу key для элемента node: перевод языка игры его сцены
// (GameLanguage), вне сцены - перевод движка.
YQLORA_API std::string gameText(const Node& node, std::string_view key);

// Левый край строки line текста layout в rect при выравнивании align.x.
YQLORA_API float lineLeft(const TextLayout& layout, std::size_t line, const Rect& rect, float align);

} // namespace yqlora
