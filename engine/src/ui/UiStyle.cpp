#include "yqlora/ui/UiStyle.hpp"

#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiTextures.hpp"

namespace yqlora {

namespace {

// Тема по умолчанию: тёмные поверхности, светлый текст, голубой акцент
// фокуса и заполнения. Цвета в sRGB.
constexpr Vec4 kText{0.93f, 0.94f, 0.96f, 1.0f};
constexpr Vec4 kTextDisabled{0.93f, 0.94f, 0.96f, 0.4f};
constexpr Vec4 kAccent{0.35f, 0.6f, 1.0f, 1.0f};
constexpr Vec4 kSurface{0.22f, 0.24f, 0.28f, 1.0f};
constexpr Vec4 kSurfaceHovered{0.28f, 0.31f, 0.36f, 1.0f};
constexpr Vec4 kSurfacePressed{0.16f, 0.18f, 0.21f, 1.0f};
constexpr Vec4 kSurfaceDisabled{0.18f, 0.19f, 0.21f, 0.7f};
constexpr Vec4 kWell{0.09f, 0.1f, 0.12f, 1.0f};
// Дорожки ползунка и полосы: светлее панели, чтобы пустая часть была видна.
constexpr Vec4 kTrack{0.3f, 0.32f, 0.36f, 1.0f};
constexpr Vec4 kOutline{0.4f, 0.42f, 0.47f, 1.0f};
constexpr Vec4 kKnob{0.92f, 0.93f, 0.95f, 1.0f};
constexpr Vec4 kScrollBar{1.0f, 1.0f, 1.0f, 0.25f};
constexpr Vec4 kPromptBackground{0.0f, 0.0f, 0.0f, 0.55f};
constexpr float kDefaultThemeFontSize = 24.0f;
constexpr float kButtonRadius = 6.0f;
constexpr float kFieldRadius = 4.0f;
constexpr float kTrackRadius = 3.0f;
// Радиус больше половины стороны делает из прямоугольника круг.
constexpr float kRound = 1000.0f;
constexpr float kFocusBorder = 2.0f;
constexpr float kThinBorder = 1.0f;
constexpr Vec4 kButtonPadding{16.0f, 8.0f, 16.0f, 8.0f};
constexpr Vec4 kFieldPadding{8.0f, 6.0f, 8.0f, 6.0f};
constexpr Vec4 kDialogPadding{24.0f, 20.0f, 24.0f, 20.0f};
constexpr float kDialogRadius = 10.0f;

const UiStyle kEmpty{};

UiStyleSet states(const UiStyle& normal, std::initializer_list<std::pair<UiState, UiStyle>> others = {})
{
    UiStyleSet set;
    set.states[static_cast<std::size_t>(UiState::Normal)] = normal;
    for (const auto& [state, style] : others) {
        set.states[static_cast<std::size_t>(state)] = style;
    }

    return set;
}

UiStyle with(UiStyle style, const Vec4& color)
{
    style.color = color;

    return style;
}

UiTheme makeDefaultTheme()
{
    UiTheme theme;
    theme.font = {builtin::kDefaultFont};
    theme.fontSize = kDefaultThemeFontSize;

    const UiStyle button{
        .color = kSurface,
        .cornerRadius = kButtonRadius,
        .textColor = kText,
        .padding = kButtonPadding,
    };
    UiStyle buttonFocused = button;
    buttonFocused.borderWidth = kFocusBorder;
    buttonFocused.borderColor = kAccent;
    UiStyle buttonDisabled = with(button, kSurfaceDisabled);
    buttonDisabled.textColor = kTextDisabled;
    theme.styles["Button"] = states(
        button,
        {{UiState::Hovered, with(button, kSurfaceHovered)},
         {UiState::Pressed, with(button, kSurfacePressed)},
         {UiState::Focused, buttonFocused},
         {UiState::Disabled, buttonDisabled}}
    );

    const UiStyle box{
        .color = kWell,
        .cornerRadius = kFieldRadius,
        .borderWidth = kThinBorder,
        .borderColor = kOutline,
        .textColor = kText,
    };
    UiStyle boxActive = box;
    boxActive.borderColor = kAccent;
    UiStyle boxDisabled = box;
    boxDisabled.textColor = kTextDisabled;
    theme.styles["CheckBox"] = states(
        box,
        {{UiState::Hovered, boxActive}, {UiState::Focused, boxActive}, {UiState::Disabled, boxDisabled}}
    );
    theme.styles["CheckBox.check"] = states({.color = kAccent, .texture = {builtin::kUiCheckmarkTexture}});

    const UiStyle track{.color = kTrack, .cornerRadius = kTrackRadius};
    const UiStyle fill{.color = kAccent, .cornerRadius = kTrackRadius};
    const UiStyle knob{.color = kKnob, .cornerRadius = kRound};
    UiStyle knobFocused = knob;
    knobFocused.borderWidth = kFocusBorder;
    knobFocused.borderColor = kAccent;
    theme.styles["Slider.track"] = states(track);
    theme.styles["Slider.fill"] = states(fill, {{UiState::Disabled, with(fill, kOutline)}});
    theme.styles["Slider.knob"] = states(
        knob,
        {{UiState::Hovered, with(knob, kText)},
         {UiState::Pressed, with(knob, kAccent)},
         {UiState::Focused, knobFocused},
         {UiState::Disabled, with(knob, kOutline)}}
    );
    theme.styles["ProgressBar.track"] = states(track);
    theme.styles["ProgressBar.fill"] = states(fill);

    const UiStyle field{
        .color = kWell,
        .cornerRadius = kFieldRadius,
        .borderWidth = kThinBorder,
        .borderColor = kOutline,
        .textColor = kText,
        .padding = kFieldPadding,
    };
    UiStyle fieldFocused = field;
    fieldFocused.borderWidth = kFocusBorder;
    fieldFocused.borderColor = kAccent;
    UiStyle fieldDisabled = field;
    fieldDisabled.textColor = kTextDisabled;
    theme.styles["LineEdit"] = states(field, {{UiState::Focused, fieldFocused}, {UiState::Disabled, fieldDisabled}});
    theme.styles["LineEdit.placeholder"] = states({.textColor = kTextDisabled});
    theme.styles["LineEdit.caret"] = states({.color = kAccent});

    theme.styles["Dropdown"] = theme.styles["Button"];
    theme.styles["Dropdown.list"] = states(
        {.color = kWell, .cornerRadius = kFieldRadius, .borderWidth = kThinBorder, .borderColor = kOutline}
    );
    const UiStyle item{.color = Vec4(0.0f), .textColor = kText, .padding = kFieldPadding};
    theme.styles["Dropdown.item"] = states(item, {{UiState::Hovered, with(item, kSurfaceHovered)}});

    theme.styles["Tabs.bar"] = states({.color = kWell});
    const UiStyle tab{.color = Vec4(0.0f), .textColor = kTextDisabled, .padding = kButtonPadding};
    UiStyle tabCurrent = with(tab, kSurface);
    tabCurrent.textColor = kText;
    theme.styles["Tabs.tab"] = states(
        tab,
        {{UiState::Hovered, with(tab, kSurfacePressed)}, {UiState::Pressed, tabCurrent}}
    );

    theme.styles["Dialog"] = states({
        .color = kSurfacePressed,
        .cornerRadius = kDialogRadius,
        .borderWidth = kThinBorder,
        .borderColor = kOutline,
        .textColor = kText,
        .padding = kDialogPadding,
    });
    theme.styles["Dialog.title"] = states({.textColor = kText});

    theme.styles["InteractionPrompt"] = states(
        {.color = kPromptBackground, .cornerRadius = kButtonRadius, .textColor = kText, .padding = kButtonPadding}
    );
    // Круг удержания: заполненные точки - цвет, пустые - цвет рамки.
    theme.styles["InteractionPrompt.hold"] = states({.color = kAccent, .borderColor = kOutline});

    theme.styles["Scroll.bar"] = states({.color = kScrollBar, .cornerRadius = kRound});

    return theme;
}

} // namespace

const UiStyle& UiStyleSet::at(UiState state) const
{
    if (const auto& own = states[static_cast<std::size_t>(state)]) {
        return *own;
    }
    const auto& normal = states[static_cast<std::size_t>(UiState::Normal)];

    return normal ? *normal : kEmpty;
}

const UiStyle& UiTheme::style(std::string_view part, UiState state) const
{
    const auto found = styles.find(part);

    return found != styles.end() ? found->second.at(state) : kEmpty;
}

const UiTheme& defaultUiTheme()
{
    static const UiTheme theme = makeDefaultTheme();

    return theme;
}

UiState stateOf(const Control& control)
{
    if (control.disabled()) {
        return UiState::Disabled;
    }
    if (control.pressed()) {
        return UiState::Pressed;
    }
    if (control.hovered()) {
        return UiState::Hovered;
    }

    return control.focused() ? UiState::Focused : UiState::Normal;
}

void drawStyle(UiDrawList& list, const Node& node, const Rect& rect, const UiStyle& style)
{
    if (style.color.a <= 0.0f && style.borderWidth <= 0.0f) {
        return;
    }
    if (style.texture.id != 0) {
        addTexture(list, node, rect, style.color, style.texture.id, true);

        return;
    }
    list.addBox(rect, style.color, {style.cornerRadius, style.borderWidth, style.borderColor});
}

Rect contentRect(const Rect& rect, const UiStyle& style)
{
    const Vec2 min = rect.position + Vec2(style.padding.x, style.padding.y);
    const Vec2 size = rect.size - Vec2(style.padding.x + style.padding.z, style.padding.y + style.padding.w);

    return {min, glm::max(size, Vec2(0.0f))};
}

} // namespace yqlora
