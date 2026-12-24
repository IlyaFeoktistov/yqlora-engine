#include "yqlora/text/FontLoader.hpp"

#include "yqlora/core/JsonId.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/resource/ResourceReferences.hpp"
#include "yqlora/text/FontData.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <array>
#include <string>

namespace yqlora {

namespace {

constexpr std::array<std::string_view, 2> kExtensions{".ttf", ".otf"};
constexpr const char* kFallbacksKey = "fallbacks";

// Открывается ли файл шрифтом FreeType: битый файл - ошибка загрузки, а не
// пустой текст потом.
bool isReadableFont(const std::string& bytes)
{
    FT_Library library = nullptr;
    if (FT_Init_FreeType(&library) != 0) {
        return false;
    }
    FT_Face face = nullptr;
    const bool readable = FT_New_Memory_Face(
                              library,
                              reinterpret_cast<const FT_Byte*>(bytes.data()),
                              static_cast<FT_Long>(bytes.size()),
                              0,
                              &face
                          )
                          == 0;
    if (face) {
        FT_Done_Face(face);
    }
    FT_Done_FreeType(library);

    return readable;
}

} // namespace

std::span<const std::string_view> FontLoader::extensions() const
{
    return kExtensions;
}

std::string_view FontLoader::kind() const
{
    return FontData::kResourceKind;
}

LoadResult FontLoader::load(const LoadRequest& request) const
{
    std::string bytes(request.bytes);
    if (bytes.empty() || !isReadableFont(bytes)) {
        return loadError("not a font FreeType can read");
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource(
        std::string(),
        FontData{.bytes = std::move(bytes), .fallbacks = fontFallbacksFromJson(request.import)}
    ));

    return result;
}

std::vector<ResourceId> fontFallbacksFromJson(const nlohmann::json& import)
{
    std::vector<ResourceId> fallbacks;
    const auto it = import.is_object() ? import.find(kFallbacksKey) : import.end();
    if (!import.is_object() || it == import.end()) {
        return fallbacks;
    }
    if (!it->is_array()) {
        log::warn("Font import setting '{}' is not a list, using none", kFallbacksKey);

        return fallbacks;
    }
    for (const nlohmann::json& item : *it) {
        if (const auto id = idFromJson(item)) {
            fallbacks.push_back(*id);
        } else {
            log::warn("Font import setting '{}' has a wrong font {}, skipped", kFallbacksKey, item.dump());
        }
    }

    return fallbacks;
}

nlohmann::json fontImportToJson(std::span<const ResourceId> fallbacks)
{
    nlohmann::json json = nlohmann::json::object();
    if (!fallbacks.empty()) {
        nlohmann::json& list = json[kFallbacksKey] = nlohmann::json::array();
        for (const ResourceId id : fallbacks) {
            list.push_back(idToJson(id));
        }
    }

    return json;
}

void fontReferences(const void* data, const ReferenceContext& /*context*/, std::vector<ResourceId>& out)
{
    const auto& font = *static_cast<const FontData*>(data);
    out.insert(out.end(), font.fallbacks.begin(), font.fallbacks.end());
}

} // namespace yqlora
