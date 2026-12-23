#include "yqlora/ui/LineEdit.hpp"

#include "yqlora/text/TextLayout.hpp"
#include "yqlora/text/Utf8.hpp"
#include "yqlora/ui/TextBlock.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;
// Ширина каретки и пустого поля, в долях кегля темы.
constexpr float kCaretShare = 0.08f;
constexpr float kMinWidthShare = 6.0f;

// Отступ каретки от левого края текста: перо глифа, с которого она
// начинается, или конец строки.
float caretOffset(const TextLayout& layout, std::size_t caret)
{
    for (const PlacedGlyph& glyph : layout.glyphs) {
        if (glyph.cluster >= caret) {
            return glyph.pen.x;
        }
    }

    return layout.lines.empty() ? 0.0f : layout.lines.front().width;
}

bool isContinuation(char byte)
{
    return (static_cast<unsigned char>(byte) & 0xC0) == 0x80;
}

} // namespace

std::size_t nextCharacter(std::string_view text, std::size_t at)
{
    return at >= text.size() ? text.size() : at + decodeUtf8(text.substr(at)).length;
}

std::size_t previousCharacter(std::string_view text, std::size_t at)
{
    if (at == 0) {
        return 0;
    }
    std::size_t result = std::min(at, text.size()) - 1;
    while (result > 0 && isContinuation(text[result])) {
        --result;
    }

    return result;
}

std::size_t characterCount(std::string_view text)
{
    std::size_t count = 0;
    for (std::size_t at = 0; at < text.size(); at = nextCharacter(text, at)) {
        ++count;
    }

    return count;
}

struct LineEdit::Layout {
    const TextLayout* text = nullptr;
    // Где текст: область содержимого и сдвиг прокрутки.
    Rect content;
};

LineEdit::LineEdit(std::string name)
    : Control(std::move(name))
    , m_block(std::make_unique<TextBlock>())
{
    setPointerFilter(PointerFilter::Stop);
    setFocusable(true);
}

LineEdit::~LineEdit() = default;

void LineEdit::setText(std::string text)
{
    m_text = std::move(text);
    m_caret = m_text.size();
}

LineEdit::Layout LineEdit::textLayout() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("LineEdit", stateOf(*this));
    const TextLayout* text = m_block->layout(
        *this,
        {.text = m_text,
         .font = look.font.id,
         .size = look.fontSize,
         .color = style.textColor,
         .wrapWidth = 0.0f,
         .richText = false}
    );

    return {text, contentRect(rect(), style)};
}

void LineEdit::scrollToCaret() const
{
    const Layout layout = textLayout();
    if (!layout.text) {
        return;
    }
    const float caret = caretOffset(*layout.text, m_caret);
    const float width = layout.content.size.x;
    if (caret - m_scroll > width) {
        m_scroll = caret - width;
    } else if (caret < m_scroll) {
        m_scroll = caret;
    }
    m_scroll = std::clamp(m_scroll, 0.0f, std::max(layout.text->size.x - width, 0.0f));
}

Vec2 LineEdit::contentMinimumSize() const
{
    const UiTheme& look = theme();
    const UiStyle& style = look.style("LineEdit", UiState::Normal);
    const float line = look.fontSize;

    return {line * kMinWidthShare, line + style.padding.y + style.padding.w};
}

void LineEdit::draw(UiDrawList& list) const
{
    const UiTheme& look = theme();
    const UiState state = stateOf(*this);
    const UiStyle& style = look.style("LineEdit", state);
    drawStyle(list, *this, rect(), style);
    scrollToCaret();
    const Layout layout = textLayout();
    list.pushClip(transformedBounds(list.transform(), layout.content));
    const Rect shifted{layout.content.position - Vec2(m_scroll, 0.0f), layout.content.size};
    if (m_text.empty() && !m_placeholder.empty()) {
        TextBlock hint;
        const UiStyle& faded = look.style("LineEdit.placeholder", state);
        if (const TextLayout* text = hint.layout(
                *this,
                {.text = m_placeholder,
                 .font = look.font.id,
                 .size = look.fontSize,
                 .color = faded.textColor,
                 .wrapWidth = 0.0f,
                 .richText = false}
            )) {
            drawText(list, *this, *text, layout.content, Vec2(0.0f, kHalf));
        }
    } else if (layout.text) {
        drawText(list, *this, *layout.text, shifted, Vec2(0.0f, kHalf));
    }
    if (focused() && layout.text) {
        const float x = shifted.position.x + caretOffset(*layout.text, m_caret);
        const float height = look.fontSize;
        const float width = look.fontSize * kCaretShare;
        const Rect caret{{x - width * kHalf, layout.content.center().y - height * kHalf}, {width, height}};
        drawStyle(list, *this, caret, look.style("LineEdit.caret", state));
    }
    list.popClip();
}

bool LineEdit::onPointerDown(MouseButton button, const Vec2& position)
{
    if (button != MouseButton::Left) {
        return false;
    }
    const Layout layout = textLayout();
    if (!layout.text) {
        return true;
    }
    // Каретка - к ближайшей границе символов.
    const float x = position.x - (layout.content.position.x - m_scroll);
    std::size_t best = m_text.size();
    float bestDistance = std::abs(caretOffset(*layout.text, best) - x);
    for (std::size_t at = 0; at < m_text.size(); at = nextCharacter(m_text, at)) {
        const float distance = std::abs(caretOffset(*layout.text, at) - x);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = at;
        }
    }
    m_caret = best;

    return true;
}

void LineEdit::onText(std::string_view text)
{
    std::string_view accepted = text;
    if (m_maxLength > 0) {
        const std::size_t room = static_cast<std::size_t>(m_maxLength)
                                 - std::min(characterCount(m_text), static_cast<std::size_t>(m_maxLength));
        std::size_t end = 0;
        for (std::size_t count = 0; end < text.size() && count < room; ++count) {
            end = nextCharacter(text, end);
        }
        accepted = text.substr(0, end);
    }
    if (accepted.empty()) {
        return;
    }
    m_text.insert(m_caret, accepted);
    m_caret += accepted.size();
    changed();
}

void LineEdit::onKey(Key key)
{
    switch (key) {
    case Key::Backspace:
        if (m_caret > 0) {
            const std::size_t from = previousCharacter(m_text, m_caret);
            m_text.erase(from, m_caret - from);
            m_caret = from;
            changed();
        }
        break;
    case Key::Delete:
        if (m_caret < m_text.size()) {
            m_text.erase(m_caret, nextCharacter(m_text, m_caret) - m_caret);
            changed();
        }
        break;
    case Key::Left: m_caret = previousCharacter(m_text, m_caret); break;
    case Key::Right: m_caret = nextCharacter(m_text, m_caret); break;
    case Key::Home: m_caret = 0; break;
    case Key::End: m_caret = m_text.size(); break;
    case Key::Enter: onSubmitted.emit(m_text); break;
    default: break;
    }
}

void LineEdit::changed()
{
    invalidateLayout();
    onTextChanged.emit(m_text);
}

} // namespace yqlora
