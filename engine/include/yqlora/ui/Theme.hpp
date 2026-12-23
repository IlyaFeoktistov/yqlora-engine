#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/ui/UiStyle.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Стиль части элемента ("Button", "Slider.knob") в одном состоянии.
struct ThemeStyle {
    std::string part;
    UiState state = UiState::Normal;
    UiStyle style{};
};

// Тема (.ytheme): шрифт, кегль и стили частей элементов. Тема на холсте или
// элементе действует на него и всё под ним; чего в ней нет (шрифт 0, кегль
// 0, часть или состояние без стиля), берётся из темы выше по дереву, а в
// конце - из темы по умолчанию (defaultUiTheme).
struct ThemeData {
    static constexpr std::string_view kResourceKind = kinds::kTheme;

    Ref<FontAsset> font{};
    float fontSize = 0.0f;
    std::vector<ThemeStyle> styles;
};

inline constexpr std::string_view kThemeFileExtension = ".ytheme";

// Тема base с наложенной поверх темой over.
YQLORA_API UiTheme overlaidTheme(const UiTheme& base, const ThemeData& over);

} // namespace yqlora

YQLORA_RECORD(
    yqlora::ThemeStyle,
    field("part", &yqlora::ThemeStyle::part),
    field("state", &yqlora::ThemeStyle::state),
    field("style", &yqlora::ThemeStyle::style)
)

YQLORA_RECORD(
    yqlora::ThemeData,
    field("font", &yqlora::ThemeData::font),
    field("fontSize", &yqlora::ThemeData::fontSize).min(0.0f),
    field("styles", &yqlora::ThemeData::styles)
)
