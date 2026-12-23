#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/text/GlyphAtlas.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

struct FT_LibraryRec_;

namespace yqlora {

class FontFace;
class ResourceCache;

// Открытые шрифты и атлас их глифов, общие для сцен служб (EngineServices).
// Шрифт открывается при первом обращении и заново, когда его ресурс
// перезагрузили; прежний остаётся жить до конца кэша, поэтому указатели на
// шрифты, которые держат разложенные тексты, не повисают.
class YQLORA_API FontCache {
public:
    explicit FontCache(ResourceCache& resources);
    ~FontCache();

    FontCache(const FontCache&) = delete;
    FontCache& operator=(const FontCache&) = delete;

    // nullptr, если font - не шрифт или не открывается.
    const FontFace* face(ResourceId font);

    // Шрифт font, его запасные по порядку и шрифт по умолчанию последним,
    // без повторов и тех, что не открылись.
    std::vector<const FontFace*> chain(ResourceId font);

    const AtlasGlyph& glyph(const FontFace& face, unsigned glyph)
    {
        return m_atlas.glyph(face, glyph);
    }

    const GlyphAtlas& atlas() const
    {
        return m_atlas;
    }

    // Атлас - ресурс времени работы (текстура) в кэше ресурсов: его
    // нынешние пиксели, отданные кэшу, если с прошлого раза появились глифы.
    ResourceId atlasTexture();

private:
    ResourceCache& m_resources;
    FT_LibraryRec_* m_library = nullptr;
    struct Opened {
        std::uint64_t revision = 0;
        const FontFace* face = nullptr;
    };
    std::map<ResourceId, Opened> m_opened;
    std::vector<std::unique_ptr<FontFace>> m_faces;
    GlyphAtlas m_atlas;
    ResourceId m_atlasTexture = 0;
    std::uint64_t m_atlasRevision = 0;
};

} // namespace yqlora
