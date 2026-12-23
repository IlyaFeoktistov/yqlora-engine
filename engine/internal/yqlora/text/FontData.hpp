#pragma once

#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Шрифт (.ttf, .otf): файл как есть, его читают FreeType и HarfBuzz
// (FontCache), и запасные шрифты из настроек импорта. Глиф, которого в
// шрифте нет, берётся из первого запасного, где он есть; последним
// всегда идёт шрифт по умолчанию (builtin::kDefaultFont).
struct FontData {
    static constexpr std::string_view kResourceKind = kinds::kFont;

    std::string bytes;
    std::vector<ResourceId> fallbacks;
};

} // namespace yqlora
