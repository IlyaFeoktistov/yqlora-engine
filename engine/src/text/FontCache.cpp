#include "yqlora/text/FontCache.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/text/FontFace.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>

namespace yqlora {

FontCache::FontCache(ResourceCache& resources)
    : m_resources(resources)
{
    if (FT_Init_FreeType(&m_library) != 0) {
        log::error("FreeType is not started: no text in the player interface");
        m_library = nullptr;
    }
}

FontCache::~FontCache()
{
    // Шрифты закрываются раньше библиотеки FreeType.
    m_faces.clear();
    if (m_library) {
        FT_Done_FreeType(m_library);
    }
    if (m_atlasTexture != 0) {
        m_resources.removeRuntime(m_atlasTexture);
    }
}

const FontFace* FontCache::face(ResourceId font)
{
    if (!m_library || font == 0) {
        return nullptr;
    }
    const LoadedData<FontData> data = m_resources.get<FontData>(font);
    if (!data) {
        return nullptr;
    }
    Opened& opened = m_opened[font];
    if (opened.face && opened.revision == data.revision) {
        return opened.face;
    }
    opened.revision = data.revision;
    opened.face = nullptr;
    if (std::unique_ptr<FontFace> face = FontFace::open(m_library, data.data->bytes, font)) {
        opened.face = face.get();
        m_faces.push_back(std::move(face));
    } else {
        log::warn("Font {:016x} does not open, its text uses the fallback fonts", font);
    }

    return opened.face;
}

std::vector<const FontFace*> FontCache::chain(ResourceId font)
{
    std::vector<ResourceId> ids{font};
    if (const LoadedData<FontData> data = m_resources.get<FontData>(font)) {
        ids.insert(ids.end(), data.data->fallbacks.begin(), data.data->fallbacks.end());
    }
    ids.push_back(builtin::kDefaultFont);
    std::vector<const FontFace*> faces;
    for (const ResourceId id : ids) {
        const FontFace* opened = face(id);
        if (opened && std::ranges::find(faces, opened) == faces.end()) {
            faces.push_back(opened);
        }
    }

    return faces;
}

ResourceId FontCache::atlasTexture()
{
    if (m_atlasTexture == 0) {
        m_atlasTexture = m_resources.addRuntime(m_atlas.texture());
        m_atlasRevision = m_atlas.revision();
    } else if (m_atlasRevision != m_atlas.revision()) {
        m_resources.updateRuntime(m_atlasTexture, m_atlas.texture());
        m_atlasRevision = m_atlas.revision();
    }

    return m_atlasTexture;
}

} // namespace yqlora
