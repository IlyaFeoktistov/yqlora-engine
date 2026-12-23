#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <memory>
#include <string>

struct FT_FaceRec_;
struct FT_LibraryRec_;
struct hb_font_t;
struct hb_blob_t;

namespace msdfgen {
class Shape;
} // namespace msdfgen

namespace yqlora {

// Размеры строки шрифта в долях кегля (em): от базовой линии вверх до
// верха букв, вниз до низа (положительное число) и промежуток между строками.
struct FontMetrics {
    float ascender = 0.0f;
    float descender = 0.0f;
    float lineGap = 0.0f;

    float lineHeight() const
    {
        return ascender + descender + lineGap;
    }
};

// Шрифт, открытый FreeType (контуры глифов) и HarfBuzz (формирование
// строк). Копия файла живёт здесь, пока они её читают.
class YQLORA_API FontFace {
public:
    // nullptr, если файл не открывается как шрифт.
    static std::unique_ptr<FontFace> open(FT_LibraryRec_* library, std::string bytes, ResourceId id);
    ~FontFace();

    FontFace(const FontFace&) = delete;
    FontFace& operator=(const FontFace&) = delete;

    // Ресурс шрифта, из которого открыт; ключ глифов в атласе.
    ResourceId id() const
    {
        return m_id;
    }

    // Номер открытия: тот же ресурс, открытый заново (файл изменился), -
    // другой шрифт с другими глифами.
    std::uint64_t serial() const
    {
        return m_serial;
    }

    const FontMetrics& metrics() const
    {
        return m_metrics;
    }

    // Есть ли в шрифте глиф символа.
    bool hasGlyph(char32_t code) const;

    // Для формирования строк: координаты HarfBuzz - в единицах em шрифта
    // (unitsPerEm), см. unitsPerEm.
    hb_font_t* hbFont() const
    {
        return m_hbFont;
    }

    float unitsPerEm() const
    {
        return m_unitsPerEm;
    }

    // Контур глифа в долях em, ось Y вверх от базовой линии. false, если
    // глиф не читается; у пустого (пробел) контуров нет.
    bool glyphShape(unsigned glyph, msdfgen::Shape& shape) const;

private:
    FontFace() = default;

    ResourceId m_id = 0;
    std::uint64_t m_serial = 0;
    std::string m_bytes;
    FT_FaceRec_* m_face = nullptr;
    hb_blob_t* m_blob = nullptr;
    hb_font_t* m_hbFont = nullptr;
    float m_unitsPerEm = 1.0f;
    FontMetrics m_metrics;
};

} // namespace yqlora
