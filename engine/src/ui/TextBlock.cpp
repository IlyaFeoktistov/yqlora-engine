#include "yqlora/ui/TextBlock.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/text/FontCache.hpp"
#include "yqlora/text/FontFace.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiStyle.hpp"

namespace yqlora {

TextRequest themedText(const UiTheme& theme, std::string text, const Vec4& color)
{
    return {
        .text = std::move(text),
        .font = theme.font.id,
        .size = theme.fontSize,
        .color = color,
        .wrapWidth = 0.0f,
        .richText = false,
    };
}

const TextLayout* TextBlock::layout(const Node& node, const TextRequest& request)
{
    if (!node.scene()) {
        return nullptr;
    }
    FontCache& fonts = node.scene()->services().fonts();
    std::vector<std::uint64_t> faces;
    for (const FontFace* face : fonts.chain(request.font)) {
        faces.push_back(face->serial());
    }
    if (m_valid && m_request == request && m_faces == faces) {
        return &m_layout;
    }
    const TextStyle style{.font = request.font, .size = request.size, .color = request.color};
    m_layout = layoutText(
        fonts,
        style,
        request.richText ? parseMarkup(request.text) : plainText(request.text),
        request.wrapWidth
    );
    m_request = request;
    m_faces = std::move(faces);
    m_valid = true;

    return &m_layout;
}

std::string gameText(const Node& node, std::string_view key)
{
    const Scene* scene = node.scene();

    return scene ? scene->services().language().translate(key) : tr(key);
}

float lineLeft(const TextLayout& layout, std::size_t line, const Rect& rect, float align)
{
    const float width = line < layout.lines.size() ? layout.lines[line].width : 0.0f;

    return rect.position.x + (rect.size.x - width) * align;
}

void drawText(UiDrawList& list, const Node& node, const TextLayout& layout, const Rect& rect, const Vec2& align)
{
    if (node.scene()) {
        drawText(list, node.scene()->services().fonts(), layout, rect, align);
    }
}

void drawText(UiDrawList& list, FontCache& fonts, const TextLayout& layout, const Rect& rect, const Vec2& align)
{
    if (layout.glyphs.empty()) {
        return;
    }
    const ResourceId atlas = fonts.atlasTexture();
    const float top = rect.position.y + (rect.size.y - layout.size.y) * align.y;
    for (const PlacedGlyph& placed : layout.glyphs) {
        const AtlasGlyph& glyph = fonts.glyph(*placed.face, placed.glyph);
        if (glyph.empty()) {
            continue;
        }
        const Vec2 pen = Vec2(lineLeft(layout, placed.line, rect, align.x), top) + placed.pen;
        // Прямоугольник глифа в em вокруг пера: ось Y в нём вверх.
        const Rect quad{
            pen + Vec2(glyph.plane.x, -glyph.plane.w) * placed.size,
            Vec2(glyph.plane.z - glyph.plane.x, glyph.plane.w - glyph.plane.y) * placed.size,
        };
        const Rect pixels{
            Vec2(static_cast<float>(glyph.x), static_cast<float>(glyph.y)),
            Vec2(static_cast<float>(glyph.width), static_cast<float>(glyph.height)),
        };
        list.addGlyph(quad, pixels, placed.color, atlas);
    }
}

} // namespace yqlora
