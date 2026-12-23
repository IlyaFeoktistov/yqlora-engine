#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/Record.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

class Control;
class Node;
class UiDrawList;

// Состояние элемента для его вида.
enum class UiState : std::uint8_t {
    Normal,
    Hovered,
    Pressed,
    Focused,
    Disabled,
};

inline constexpr std::size_t kUiStateCount = 5;

// Вид ресурса для полей Ref<TextureAsset> и Ref<FontAsset> в открытых
// типах: сами данные текстур и шрифтов - внутренние типы движка.
struct TextureAsset {
    static constexpr std::string_view kResourceKind = kinds::kTexture;
};

struct FontAsset {
    static constexpr std::string_view kResourceKind = kinds::kFont;
};

// Вид поверхности элемента в одном состоянии: заливка, скругление и рамка
// (или текстура из девяти частей вместо них), цвет текста и отступы
// содержимого от краёв (левый, верхний, правый, нижний).
struct UiStyle {
    // sRGB; альфа 0 - без фона.
    Vec4 color{0.0f};
    // Пусто - прямоугольник со скруглением cornerRadius и рамкой.
    Ref<TextureAsset> texture{};
    float cornerRadius = 0.0f;
    float borderWidth = 0.0f;
    Vec4 borderColor{0.0f};
    Vec4 textColor{1.0f};
    Vec4 padding{0.0f};
};

// Стили части элемента по состояниям; состояние без своего - как Normal.
struct YQLORA_API UiStyleSet {
    std::array<std::optional<UiStyle>, kUiStateCount> states{};

    const UiStyle& at(UiState state) const;
};

// Вид элементов: шрифт и кегль текста и стили частей элементов по именам
// ("Button", "Slider.track"). Тема по умолчанию (defaultUiTheme) собрана в
// коде; свои темы - ресурсы (UI.6).
struct YQLORA_API UiTheme {
    Ref<FontAsset> font{};
    float fontSize = 0.0f;
    std::map<std::string, UiStyleSet, std::less<>> styles;

    // Стиль части part в состоянии state; части нет - пустой (без фона).
    const UiStyle& style(std::string_view part, UiState state) const;
};

YQLORA_API const UiTheme& defaultUiTheme();

// Состояние элемента: выключен, зажат, под указателем, в фокусе - в этом
// порядке старшинства.
YQLORA_API UiState stateOf(const Control& control);

// Рисует поверхность style в rect: текстуру из девяти частей или
// прямоугольник со скруглением и рамкой. node - чьи ресурсы.
YQLORA_API void drawStyle(UiDrawList& list, const Node& node, const Rect& rect, const UiStyle& style);

// rect без отступов style.padding.
YQLORA_API Rect contentRect(const Rect& rect, const UiStyle& style);

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::UiState, "Normal", "Hovered", "Pressed", "Focused", "Disabled")

YQLORA_RECORD(
    yqlora::UiStyle,
    field("color", &yqlora::UiStyle::color, PropertyHint::Color),
    field("texture", &yqlora::UiStyle::texture),
    field("cornerRadius", &yqlora::UiStyle::cornerRadius).min(0.0f),
    field("borderWidth", &yqlora::UiStyle::borderWidth).min(0.0f),
    field("borderColor", &yqlora::UiStyle::borderColor, PropertyHint::Color),
    field("textColor", &yqlora::UiStyle::textColor, PropertyHint::Color),
    field("padding", &yqlora::UiStyle::padding)
)
