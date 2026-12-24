#include "yqlora/ui/Theme.hpp"

#include "yqlora/resource/ResourceReferences.hpp"

namespace yqlora {

UiTheme overlaidTheme(const UiTheme& base, const ThemeData& over)
{
    UiTheme theme = base;
    if (over.font.id != 0) {
        theme.font = over.font;
    }
    if (over.fontSize > 0.0f) {
        theme.fontSize = over.fontSize;
    }
    for (const ThemeStyle& entry : over.styles) {
        theme.styles[entry.part].states[static_cast<std::size_t>(entry.state)] = entry.style;
    }

    return theme;
}

void themeReferences(const void* data, const ReferenceContext& /*context*/, std::vector<ResourceId>& out)
{
    collectResourceIds(PropertyStorage<ThemeData>::store(*static_cast<const ThemeData*>(data)), out);
}

} // namespace yqlora
