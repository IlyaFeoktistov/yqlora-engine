#include "yqlora/text/TextLayout.hpp"

#include "yqlora/text/FontCache.hpp"
#include "yqlora/text/FontFace.hpp"
#include "yqlora/text/Utf8.hpp"

#include <hb.h>

#include <algorithm>
#include <memory>
#include <string_view>

namespace yqlora {

namespace {

constexpr char kNewline = '\n';

bool isSpace(char32_t code)
{
    return code == U' ' || code == U'\t';
}

// Глиф после формирования, ещё не на строке.
struct ShapedGlyph {
    const FontFace* face = nullptr;
    unsigned glyph = 0;
    // Байт абзаца, с которого начинается его кластер.
    std::size_t cluster = 0;
    float advance = 0.0f;
    Vec2 offset{0.0f};
    float size = 0.0f;
    Vec4 color{1.0f};
    // Пробел: строку можно порвать после него, в ширину строки в её конце он не входит.
    bool space = false;
};

// Кусок абзаца с одним шрифтом и одним видом.
struct Run {
    std::size_t begin = 0;
    std::size_t end = 0;
    const FontFace* face = nullptr;
    float size = 0.0f;
    Vec4 color{1.0f};
};

using HbBuffer = std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)>;

// Шрифт для символа: первый в цепочке, где он есть; пробел и
// неизвестный - тот, что был до него, чтобы не рвать кусок.
const FontFace* faceFor(char32_t code, const std::vector<const FontFace*>& chain, const FontFace* previous)
{
    if (previous && (isSpace(code) || previous->hasGlyph(code))) {
        return previous;
    }
    for (const FontFace* face : chain) {
        if (face->hasGlyph(code)) {
            return face;
        }
    }

    return previous ? previous : chain.front();
}

// Куски абзаца paragraph (байты begin..end текста) по шрифтам и отрезкам вида.
std::vector<Run> splitRuns(
    std::string_view text,
    std::size_t begin,
    std::size_t end,
    const std::vector<TextSpan>& spans,
    const TextStyle& style,
    const std::vector<const FontFace*>& chain
)
{
    std::vector<Run> runs;
    const FontFace* face = nullptr;
    auto span = spans.begin();
    for (std::size_t i = begin; i < end;) {
        while (span != spans.end() && span->end <= i) {
            ++span;
        }
        const DecodedChar decoded = decodeUtf8(text.substr(i, end - i));
        face = faceFor(decoded.code, chain, face);
        const float size = span != spans.end() && span->size ? *span->size : style.size;
        const Vec4 color = span != spans.end() && span->color ? *span->color : style.color;
        if (runs.empty() || runs.back().face != face || runs.back().size != size || runs.back().color != color) {
            runs.push_back({.begin = i, .end = i, .face = face, .size = size, .color = color});
        }
        i += decoded.length;
        runs.back().end = i;
    }

    return runs;
}

// TODO: двунаправленный текст (UAX #9, например SheenBidi): куски справа
// налево формируются верно, но строка из кусков разных направлений идёт
// слева направо в порядке текста.
void shapeRun(hb_buffer_t* buffer, std::string_view text, const Run& run, std::vector<ShapedGlyph>& out)
{
    hb_buffer_clear_contents(buffer);
    // Весь текст для окружения (кернинг и лигатуры на стыке кусков), формируется только кусок.
    hb_buffer_add_utf8(
        buffer,
        text.data(),
        static_cast<int>(text.size()),
        static_cast<unsigned int>(run.begin),
        static_cast<int>(run.end - run.begin)
    );
    hb_buffer_guess_segment_properties(buffer);
    hb_shape(run.face->hbFont(), buffer, nullptr, 0);
    unsigned int count = 0;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
    const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);
    const float toUnits = run.size / run.face->unitsPerEm();
    for (unsigned int i = 0; i < count; ++i) {
        const std::size_t cluster = infos[i].cluster;
        out.push_back({
            .face = run.face,
            .glyph = infos[i].codepoint,
            .cluster = cluster,
            .advance = static_cast<float>(positions[i].x_advance) * toUnits,
            .offset = Vec2(static_cast<float>(positions[i].x_offset), static_cast<float>(positions[i].y_offset))
                      * toUnits,
            .size = run.size,
            .color = run.color,
            .space = isSpace(decodeUtf8(text.substr(cluster)).code),
        });
    }
}

// Конец строки, которая начинается с глифа first: индекс глифа, с которого
// начнётся следующая.
// TODO: правила переноса Unicode (UAX #14, например libunibreak): сейчас
// строка рвётся только после пробелов, а у письменностей без пробелов
// (китайская, японская) - лишь посреди слова, когда оно не помещается.
std::size_t lineEnd(const std::vector<ShapedGlyph>& glyphs, std::size_t first, float wrapWidth)
{
    if (wrapWidth <= 0.0f) {
        return glyphs.size();
    }
    float width = 0.0f;
    std::size_t lastBreak = first;
    for (std::size_t i = first; i < glyphs.size(); ++i) {
        // После пробела можно порвать, а сам он может вылезти за край.
        if (glyphs[i].space) {
            width += glyphs[i].advance;
            lastBreak = i + 1;
            continue;
        }
        if (width + glyphs[i].advance > wrapWidth && i > first) {
            return lastBreak > first ? lastBreak : i;
        }
        width += glyphs[i].advance;
    }

    return glyphs.size();
}

// Ставит глифы first..last одной строкой с верхом top; возвращает её.
TextLine placeLine(
    const std::vector<ShapedGlyph>& glyphs,
    std::size_t first,
    std::size_t last,
    float top,
    const FontFace& emptyFace,
    float emptySize,
    TextLayout& layout
)
{
    float ascender = 0.0f;
    float rest = 0.0f;
    for (std::size_t i = first; i < last; ++i) {
        const FontMetrics& metrics = glyphs[i].face->metrics();
        ascender = std::max(ascender, metrics.ascender * glyphs[i].size);
        rest = std::max(rest, (metrics.descender + metrics.lineGap) * glyphs[i].size);
    }
    // Пустая строка высотой как строка основного шрифта.
    if (first == last) {
        ascender = emptyFace.metrics().ascender * emptySize;
        rest = (emptyFace.metrics().descender + emptyFace.metrics().lineGap) * emptySize;
    }
    TextLine line{.top = top, .baseline = top + ascender, .height = ascender + rest};
    float pen = 0.0f;
    float width = 0.0f;
    for (std::size_t i = first; i < last; ++i) {
        const ShapedGlyph& glyph = glyphs[i];
        layout.glyphs.push_back({
            .face = glyph.face,
            .glyph = glyph.glyph,
            .pen = Vec2(pen + glyph.offset.x, line.baseline - glyph.offset.y),
            .size = glyph.size,
            .color = glyph.color,
            .line = layout.lines.size(),
            .cluster = glyph.cluster,
        });
        pen += glyph.advance;
        if (!glyph.space) {
            width = pen;
        }
    }
    line.width = width;

    return line;
}

} // namespace

TextLayout layoutText(FontCache& fonts, const TextStyle& style, const MarkedText& text, float wrapWidth)
{
    TextLayout layout;
    const std::vector<const FontFace*> chain = fonts.chain(style.font);
    if (chain.empty()) {
        return layout;
    }
    const HbBuffer buffer(hb_buffer_create(), &hb_buffer_destroy);
    const std::string_view all = text.text;
    float top = 0.0f;
    std::size_t begin = 0;
    for (;;) {
        // Абзацы по "\n": каждый формируется сам по себе.
        const std::size_t newline = all.find(kNewline, begin);
        const std::size_t end = newline == std::string_view::npos ? all.size() : newline;
        std::vector<ShapedGlyph> glyphs;
        for (const Run& run : splitRuns(all, begin, end, text.spans, style, chain)) {
            shapeRun(buffer.get(), all, run, glyphs);
        }
        std::size_t first = 0;
        do {
            const std::size_t last = lineEnd(glyphs, first, wrapWidth);
            const TextLine line = placeLine(glyphs, first, last, top, *chain.front(), style.size, layout);
            layout.lines.push_back(line);
            layout.size.x = std::max(layout.size.x, line.width);
            top += line.height;
            first = last;
        } while (first < glyphs.size());
        if (newline == std::string_view::npos) {
            break;
        }
        begin = newline + 1;
    }
    layout.size.y = top;

    return layout;
}

} // namespace yqlora
