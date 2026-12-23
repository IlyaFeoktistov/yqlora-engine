#include "yqlora/text/FontFace.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include <hb-ot.h>
#include <hb.h>

#include <msdfgen.h>

#include <atomic>

namespace yqlora {

namespace {

std::atomic<std::uint64_t> g_nextSerial{1};

// Контур FreeType в форму msdfgen: координаты шрифта, умноженные на scale.
struct OutlineContext {
    double scale = 1.0;
    msdfgen::Point2 position;
    msdfgen::Shape* shape = nullptr;
    msdfgen::Contour* contour = nullptr;
};

msdfgen::Point2 pointOf(const FT_Vector& vector, double scale)
{
    return {scale * static_cast<double>(vector.x), scale * static_cast<double>(vector.y)};
}

int moveTo(const FT_Vector* to, void* user)
{
    auto* context = static_cast<OutlineContext*>(user);
    if (!context->contour || !context->contour->edges.empty()) {
        context->contour = &context->shape->addContour();
    }
    context->position = pointOf(*to, context->scale);

    return 0;
}

int lineTo(const FT_Vector* to, void* user)
{
    auto* context = static_cast<OutlineContext*>(user);
    const msdfgen::Point2 end = pointOf(*to, context->scale);
    if (end != context->position) {
        context->contour->addEdge(msdfgen::EdgeHolder(context->position, end));
        context->position = end;
    }

    return 0;
}

int conicTo(const FT_Vector* control, const FT_Vector* to, void* user)
{
    auto* context = static_cast<OutlineContext*>(user);
    const msdfgen::Point2 end = pointOf(*to, context->scale);
    if (end != context->position) {
        context->contour->addEdge(msdfgen::EdgeHolder(context->position, pointOf(*control, context->scale), end));
        context->position = end;
    }

    return 0;
}

int cubicTo(const FT_Vector* first, const FT_Vector* second, const FT_Vector* to, void* user)
{
    auto* context = static_cast<OutlineContext*>(user);
    const msdfgen::Point2 end = pointOf(*to, context->scale);
    const msdfgen::Point2 a = pointOf(*first, context->scale);
    const msdfgen::Point2 b = pointOf(*second, context->scale);
    // Кривая, которая начинается и кончается в одной точке, - не пустая, если она изгибается.
    if (end != context->position || msdfgen::crossProduct(a - end, b - end) != 0.0) {
        context->contour->addEdge(msdfgen::EdgeHolder(context->position, a, b, end));
        context->position = end;
    }

    return 0;
}

} // namespace

std::unique_ptr<FontFace> FontFace::open(FT_LibraryRec_* library, std::string bytes, ResourceId id)
{
    std::unique_ptr<FontFace> face(new FontFace());
    face->m_id = id;
    face->m_serial = g_nextSerial++;
    face->m_bytes = std::move(bytes);
    const auto* data = reinterpret_cast<const FT_Byte*>(face->m_bytes.data());
    if (FT_New_Memory_Face(library, data, static_cast<FT_Long>(face->m_bytes.size()), 0, &face->m_face) != 0) {
        face->m_face = nullptr;

        return nullptr;
    }
    face->m_blob = hb_blob_create(
        face->m_bytes.data(),
        static_cast<unsigned int>(face->m_bytes.size()),
        HB_MEMORY_MODE_READONLY,
        nullptr,
        nullptr
    );
    hb_face_t* hbFace = hb_face_create(face->m_blob, 0);
    face->m_hbFont = hb_font_create(hbFace);
    hb_face_destroy(hbFace);
    const unsigned int upem = face->m_face->units_per_EM != 0 ? face->m_face->units_per_EM : 1;
    face->m_unitsPerEm = static_cast<float>(upem);
    hb_font_set_scale(face->m_hbFont, static_cast<int>(upem), static_cast<int>(upem));

    hb_font_extents_t extents{};
    hb_font_get_h_extents(face->m_hbFont, &extents);
    face->m_metrics = {
        .ascender = static_cast<float>(extents.ascender) / face->m_unitsPerEm,
        .descender = -static_cast<float>(extents.descender) / face->m_unitsPerEm,
        .lineGap = static_cast<float>(extents.line_gap) / face->m_unitsPerEm,
    };

    return face;
}

FontFace::~FontFace()
{
    if (m_hbFont) {
        hb_font_destroy(m_hbFont);
    }
    if (m_blob) {
        hb_blob_destroy(m_blob);
    }
    if (m_face) {
        FT_Done_Face(m_face);
    }
}

bool FontFace::hasGlyph(char32_t code) const
{
    hb_codepoint_t glyph = 0;

    return hb_font_get_nominal_glyph(m_hbFont, code, &glyph) != 0;
}

bool FontFace::glyphShape(unsigned glyph, msdfgen::Shape& shape) const
{
    if (FT_Load_Glyph(m_face, glyph, FT_LOAD_NO_SCALE) != 0) {
        return false;
    }
    shape.contours.clear();
    shape.setYAxisOrientation(msdfgen::Y_UPWARD);
    OutlineContext context;
    context.scale = 1.0 / static_cast<double>(m_unitsPerEm);
    context.shape = &shape;
    FT_Outline_Funcs functions{};
    functions.move_to = &moveTo;
    functions.line_to = &lineTo;
    functions.conic_to = &conicTo;
    functions.cubic_to = &cubicTo;
    if (FT_Outline_Decompose(&m_face->glyph->outline, &functions, &context) != 0) {
        return false;
    }
    if (!shape.contours.empty() && shape.contours.back().edges.empty()) {
        shape.contours.pop_back();
    }

    return true;
}

} // namespace yqlora
