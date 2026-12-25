#include "yqlora/ui/UiTypes.hpp"

#include "yqlora/gameplay/Interactor.hpp"
#include "yqlora/reflection/TypeCategories.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/ui/BoxContainer.hpp"
#include "yqlora/ui/Button.hpp"
#include "yqlora/ui/Center.hpp"
#include "yqlora/ui/CheckBox.hpp"
#include "yqlora/ui/Container.hpp"
#include "yqlora/ui/Control.hpp"
#include "yqlora/ui/Dialog.hpp"
#include "yqlora/ui/Dropdown.hpp"
#include "yqlora/ui/Grid.hpp"
#include "yqlora/ui/Image.hpp"
#include "yqlora/ui/InteractionPrompt.hpp"
#include "yqlora/ui/Label.hpp"
#include "yqlora/ui/LineEdit.hpp"
#include "yqlora/ui/Margin.hpp"
#include "yqlora/ui/MenuActions.hpp"
#include "yqlora/ui/Panel.hpp"
#include "yqlora/ui/ProgressBar.hpp"
#include "yqlora/ui/RectTransform.hpp"
#include "yqlora/ui/Scroll.hpp"
#include "yqlora/ui/SettingsMenu.hpp"
#include "yqlora/ui/Slider.hpp"
#include "yqlora/ui/Tabs.hpp"
#include "yqlora/ui/Theme.hpp"
#include "yqlora/ui/UiCanvas.hpp"
#include "yqlora/ui/UiInputSystem.hpp"
#include "yqlora/ui/UiScreen.hpp"
#include "yqlora/ui/UiScreens.hpp"
#include "yqlora/ui/UiSystem.hpp"

namespace yqlora {

void registerUiTypes(TypeRegistry& registry)
{
    registry.registerSystem<UiSystem>();
    registry.registerSystem<UiInputSystem>();

    registry.registerComponent<RectTransform>()
        .property("anchorMin", &RectTransform::anchorMin, &RectTransform::setAnchorMin)
        .property("anchorMax", &RectTransform::anchorMax, &RectTransform::setAnchorMax)
        .property("offsetMin", &RectTransform::offsetMin, &RectTransform::setOffsetMin)
        .property("offsetMax", &RectTransform::offsetMax, &RectTransform::setOffsetMax)
        .property("pivot", &RectTransform::pivot, &RectTransform::setPivot)
        .property("rotation", &RectTransform::rotationDegrees, &RectTransform::setRotationDegrees, PropertyHint::Angle)
        .property("scale", &RectTransform::scale, &RectTransform::setScale)
        .property("minSize", &RectTransform::minSize, &RectTransform::setMinSize)
        .property("horizontalFit", &RectTransform::horizontalFit, &RectTransform::setHorizontalFit)
        .property("verticalFit", &RectTransform::verticalFit, &RectTransform::setVerticalFit)
        .property("horizontalExpand", &RectTransform::horizontalExpand, &RectTransform::setHorizontalExpand)
        .property("verticalExpand", &RectTransform::verticalExpand, &RectTransform::setVerticalExpand)
        .property("stretchRatio", &RectTransform::stretchRatio, &RectTransform::setStretchRatio)
        .min(0.0f);

    registry.registerNode<Control>()
        .property("clipChildren", &Control::clipChildren, &Control::setClipChildren)
        .property("disabled", &Control::disabled, &Control::setDisabled)
        .property("theme", &Control::themeOverride, &Control::setThemeOverride)
        .resource(ThemeData::kResourceKind)
        .property("pointerFilter", &Control::pointerFilter, &Control::setPointerFilter)
        .property("focusable", &Control::focusable, &Control::setFocusable)
        .property("focusUp", &Control::focusUp, &Control::setFocusUp)
        .property("focusDown", &Control::focusDown, &Control::setFocusDown)
        .property("focusLeft", &Control::focusLeft, &Control::setFocusLeft)
        .property("focusRight", &Control::focusRight, &Control::setFocusRight)
        .method("hovered", &Control::hovered)
        .method("pressed", &Control::pressed)
        .method("focused", &Control::focused)
        .method("grabFocus", &Control::grabFocus)
        .event("onFocusEntered", &Control::onFocusEntered)
        .event("onFocusExited", &Control::onFocusExited)
        .event("onPointerEntered", &Control::onPointerEntered)
        .event("onPointerExited", &Control::onPointerExited)
        .method("position", &Control::position)
        .method("size", &Control::size)
        .method("minimumSize", &Control::minimumSize)
        .method("setAnchorPreset", &Control::setAnchorPreset, {{"preset"}});

    registry.registerNode<UiCanvas>()
        .guide(std::string(guides::kUi))
        .property("order", &UiCanvas::order, &UiCanvas::setOrder)
        .property("theme", &UiCanvas::theme, &UiCanvas::setTheme)
        .resource(ThemeData::kResourceKind)
        .property("scaleMode", &UiCanvas::scaleMode, &UiCanvas::setScaleMode)
        .property("referenceResolution", &UiCanvas::referenceResolution, &UiCanvas::setReferenceResolution)
        .shownWhen("scaleMode", {std::string(enumName(CanvasScale::ReferenceResolution))})
        .property("match", &UiCanvas::match, &UiCanvas::setMatch)
        .shownWhen("scaleMode", {std::string(enumName(CanvasScale::ReferenceResolution))})
        .property("pixelScale", &UiCanvas::pixelScale, &UiCanvas::setPixelScale)
        .shownWhen("scaleMode", {std::string(enumName(CanvasScale::ConstantPixelSize))})
        .min(0.0f)
        .method("scaleFactor", &UiCanvas::scaleFactor)
        .method("size", &UiCanvas::size);

    registry.registerNode<Container>();
    registry.registerNode<BoxContainer>()
        .property("separation", &BoxContainer::separation, &BoxContainer::setSeparation)
        .min(0.0f)
        .property("alignment", &BoxContainer::alignment, &BoxContainer::setAlignment);
    registry.registerNode<VBox>();
    registry.registerNode<HBox>();
    registry.registerNode<Grid>()
        .property("columns", &Grid::columns, &Grid::setColumns)
        .min(1.0f)
        .property("separation", &Grid::separation, &Grid::setSeparation);
    registry.registerNode<Margin>()
        .property("marginMin", &Margin::marginMin, &Margin::setMarginMin)
        .property("marginMax", &Margin::marginMax, &Margin::setMarginMax);
    registry.registerNode<Center>();

    registry.registerNode<Panel>()
        .property("color", &Panel::color, &Panel::setColor, PropertyHint::Color)
        .property("texture", &Panel::texture, &Panel::setTexture)
        .resource(TextureData::kResourceKind);
    registry.registerNode<Image>()
        .property("texture", &Image::texture, &Image::setTexture)
        .resource(TextureData::kResourceKind)
        .property("color", &Image::color, &Image::setColor, PropertyHint::Color)
        .property("mode", &Image::mode, &Image::setMode);
    registry.registerNode<Label>()
        .property("text", &Label::text, &Label::setText, PropertyHint::Multiline)
        .property("font", &Label::font, &Label::setFont)
        .resource(FontData::kResourceKind)
        .property("fontSize", &Label::fontSize, &Label::setFontSize)
        .min(1.0f)
        .property("color", &Label::color, &Label::setColor, PropertyHint::Color)
        .property("align", &Label::align, &Label::setAlign)
        .property("verticalAlign", &Label::verticalAlign, &Label::setVerticalAlign)
        .property("wrap", &Label::wrap, &Label::setWrap)
        .property("richText", &Label::richText, &Label::setRichText)
        .property("translate", &Label::translate, &Label::setTranslate)
        .method("shownText", &Label::shownText)
        .method("textSize", &Label::textSize);

    registry.registerComponent<UiScreen>()
        .category(std::string(categories::kInterface))
        .requiresNode<Control>()
        .property("modal", &UiScreen::modal, &UiScreen::setModal)
        .property("needsCursor", &UiScreen::needsCursor, &UiScreen::setNeedsCursor)
        .property("pausesGame", &UiScreen::pausesGame, &UiScreen::setPausesGame)
        .property("firstFocus", &UiScreen::firstFocus, &UiScreen::setFirstFocus)
        .method("open", &UiScreen::open)
        .event("onOpened", &UiScreen::onOpened)
        .event("onClosed", &UiScreen::onClosed);
    registry.registerComponent<MenuActions>()
        .category(std::string(categories::kInterface))
        .guide(std::string(guides::kUi))
        .property("targetScene", &MenuActions::targetScene)
        .property("inBackground", &MenuActions::inBackground)
        .property("screen", &MenuActions::screen)
        .property("screenNode", &MenuActions::screenNode)
        .node<Control>()
        .property("openOnAction", &MenuActions::openOnAction, PropertyHint::InputActionName)
        .method("loadScene", &MenuActions::loadScene)
        .method("openScreen", &MenuActions::openScreen)
        .method("closeScreen", &MenuActions::closeScreen)
        .method("closeAllScreens", &MenuActions::closeAllScreens)
        .method("quitGame", &MenuActions::quitGame);
    registry.registerComponent<SettingsMenu>()
        .category(std::string(categories::kInterface))
        .guide(std::string(guides::kUi))
        .property("resolution", &SettingsMenu::resolution)
        .node<Dropdown>()
        .property("windowMode", &SettingsMenu::windowMode)
        .node<Dropdown>()
        .property("vsync", &SettingsMenu::vsync)
        .node<CheckBox>()
        .property("shadows", &SettingsMenu::shadows)
        .node<CheckBox>()
        .property("shadowQuality", &SettingsMenu::shadowQuality)
        .node<Dropdown>()
        .property("renderScale", &SettingsMenu::renderScale)
        .node<Slider>()
        .property("language", &SettingsMenu::language)
        .node<Dropdown>()
        .property("bindings", &SettingsMenu::bindings)
        .node<Control>()
        .property("volumes", &SettingsMenu::volumes)
        .node<Control>()
        .property("volumeBuses", &SettingsMenu::volumeBuses)
        .property("headphones", &SettingsMenu::headphones)
        .node<CheckBox>()
        .property("acoustics", &SettingsMenu::acoustics)
        .node<CheckBox>()
        .property("status", &SettingsMenu::status)
        .node<Label>()
        .method("refresh", &SettingsMenu::refresh)
        .method("resetAll", &SettingsMenu::resetAll);
    registry.registerComponent<UiScreens>()
        .category(std::string(categories::kInterface))
        .guide(std::string(guides::kUi))
        .requiresNode<UiCanvas>()
        .method("push", static_cast<Node* (UiScreens::*)(const Ref<Prefab>&)>(&UiScreens::push), {{"screen"}})
        .method("pop", &UiScreens::pop)
        .method("popAll", &UiScreens::popAll)
        .method("top", &UiScreens::top)
        .method("size", &UiScreens::size);

    registry.registerNode<Button>()
        .property("text", &Button::text, &Button::setText)
        .property("translate", &Button::translate, &Button::setTranslate)
        .property("icon", &Button::icon, &Button::setIcon)
        .property("toggleMode", &Button::toggleMode, &Button::setToggleMode)
        .property("toggled", &Button::toggled, &Button::setToggled)
        .event("onPressed", &Button::onPressed)
        .event("onToggled", &Button::onToggled, {"toggled"})
        .method("press", &Button::press);
    registry.registerNode<CheckBox>();
    registry.registerNode<Slider>()
        .property("value", &Slider::value, &Slider::setValue)
        .property("minValue", &Slider::minValue, &Slider::setMinValue)
        .property("maxValue", &Slider::maxValue, &Slider::setMaxValue)
        .property("step", &Slider::step, &Slider::setStep)
        .min(0.0f)
        .event("onValueChanged", &Slider::onValueChanged, {"value"});
    registry.registerNode<ProgressBar>()
        .property("value", &ProgressBar::value, &ProgressBar::setValue)
        .property("minValue", &ProgressBar::minValue, &ProgressBar::setMinValue)
        .property("maxValue", &ProgressBar::maxValue, &ProgressBar::setMaxValue)
        .method("fraction", &ProgressBar::fraction);
    registry.registerNode<LineEdit>()
        .property("text", &LineEdit::text, &LineEdit::setText)
        .property("placeholder", &LineEdit::placeholder, &LineEdit::setPlaceholder)
        .property("maxLength", &LineEdit::maxLength, &LineEdit::setMaxLength)
        .min(0.0f)
        .event("onTextChanged", &LineEdit::onTextChanged, {"text"})
        .event("onSubmitted", &LineEdit::onSubmitted, {"text"});
    registry.registerNode<InteractionPrompt>()
        .property("interactor", &InteractionPrompt::interactor, &InteractionPrompt::setInteractor)
        .method("shownText", &InteractionPrompt::shownText)
        .method("holdProgress", &InteractionPrompt::holdProgress);
    registry.registerNode<Dropdown>()
        .property("items", &Dropdown::items, &Dropdown::setItems)
        .property("selected", &Dropdown::selected, &Dropdown::setSelected)
        .min(-1.0f)
        .method("selectedItem", &Dropdown::selectedItem)
        .method("openList", &Dropdown::openList)
        .method("closeList", &Dropdown::closeList)
        .event("onSelected", &Dropdown::onSelected, {"index"});
    registry.registerNode<Tabs>()
        .property("current", &Tabs::current, &Tabs::setCurrent)
        .min(0.0f)
        .event("onTabChanged", &Tabs::onTabChanged, {"index"});
    registry.registerNode<Dialog>()
        .property("title", &Dialog::title, &Dialog::setTitle)
        .property("text", &Dialog::text, &Dialog::setText, PropertyHint::Multiline)
        .property("buttons", &Dialog::buttons, &Dialog::setButtons)
        .method("show", &Dialog::show)
        .method("close", &Dialog::close, {{"index"}})
        .event("onClosed", &Dialog::onClosed, {"index"});
    registry.registerNode<Scroll>()
        .property("horizontal", &Scroll::horizontal, &Scroll::setHorizontal)
        .property("vertical", &Scroll::vertical, &Scroll::setVertical)
        .property("offset", &Scroll::offset, &Scroll::setOffset)
        .method("maxOffset", &Scroll::maxOffset)
        .event("onScrolled", &Scroll::onScrolled, {"offset"});
}

} // namespace yqlora
