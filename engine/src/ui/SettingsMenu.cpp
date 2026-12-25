#include "yqlora/ui/SettingsMenu.hpp"

#include "yqlora/audio/AudioChoice.hpp"
#include "yqlora/audio/AudioSettings.hpp"
#include "yqlora/core/Display.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/i18n/GameLanguage.hpp"
#include "yqlora/i18n/Translate.hpp"
#include "yqlora/input/Input.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/input/InputControl.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/render/GraphicsChoice.hpp"
#include "yqlora/render/GraphicsSettings.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/BoxContainer.hpp"
#include "yqlora/ui/Button.hpp"
#include "yqlora/ui/CheckBox.hpp"
#include "yqlora/ui/Dropdown.hpp"
#include "yqlora/ui/Label.hpp"
#include "yqlora/ui/Slider.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace yqlora {

namespace {

// Ширина названия действия в строке привязок, в единицах холста.
constexpr float kActionLabelWidth = 360.0f;
// Шаг ползунков масштаба рендера и громкости.
constexpr float kRenderScaleStep = 0.05f;
constexpr float kVolumeStep = 0.05f;
// Префиксы ключей текстов меню: подписи действий и значений.
constexpr std::string_view kActionPrefix = "action.";
constexpr std::string_view kBusPrefix = "bus.";
constexpr std::string_view kEnumPrefix = "enum.";
constexpr std::string_view kPressKey = "settings.pressKey";
constexpr std::string_view kTakenBy = "settings.takenBy";
constexpr std::string_view kNoBinding = "settings.noBinding";
// Ключ перевода игры с названием языка на нём самом.
constexpr std::string_view kLanguageName = "language.name";

std::string resolutionText(const Resolution& resolution)
{
    return std::to_string(resolution.width) + " x " + std::to_string(resolution.height);
}

template <typename Enum>
std::vector<std::string> enumTexts(const auto& translate)
{
    std::vector<std::string> texts;
    for (const std::string_view name : EnumNames<Enum>::names) {
        texts.push_back(translate(std::string(kEnumPrefix) + std::string(name)));
    }

    return texts;
}

} // namespace

std::string SettingsMenu::text(std::string_view key) const
{
    return owner()->scene()->services().language().translate(key);
}

void SettingsMenu::onStart()
{
    buildBindingRows();
    buildVolumeRows();
    connectControls();
    refresh();
}

void SettingsMenu::connectControls()
{
    Scene& current = *owner()->scene();
    if (auto* list = current.find<Dropdown>(resolution)) {
        list->onSelected
            .connect(
                *this,
                [this](int index) {
                    const auto& all = owner()->scene()->services().display().resolutions();
                    if (!m_refreshing && index >= 0 && index < static_cast<int>(all.size())) {
                        owner()->scene()->services().display().setResolution(all[static_cast<std::size_t>(index)]);
                    }
                }
            )
            .release();
    }
    if (auto* list = current.find<Dropdown>(windowMode)) {
        list->onSelected
            .connect(
                *this,
                [this](int index) {
                    if (!m_refreshing && index >= 0) {
                        owner()->scene()->services().display().setWindowMode(static_cast<WindowMode>(index));
                    }
                }
            )
            .release();
    }
    if (auto* box = current.find<CheckBox>(vsync)) {
        box->onToggled
            .connect(
                *this,
                [this](bool on) {
                    if (!m_refreshing) {
                        owner()->scene()->services().display().setVsync(on);
                    }
                }
            )
            .release();
    }
    if (auto* box = current.find<CheckBox>(shadows)) {
        box->onToggled
            .connect(
                *this,
                [this](bool on) {
                    if (!m_refreshing) {
                        owner()->scene()->services().graphics().setShadows(on);
                    }
                }
            )
            .release();
    }
    if (auto* box = current.find<CheckBox>(headphones)) {
        box->onToggled
            .connect(
                *this,
                [this](bool on) {
                    if (!m_refreshing) {
                        owner()->scene()->services().audioChoice().setHeadphones(on);
                    }
                }
            )
            .release();
    }
    if (auto* box = current.find<CheckBox>(acoustics)) {
        box->onToggled
            .connect(
                *this,
                [this](bool on) {
                    if (!m_refreshing) {
                        owner()->scene()->services().audioChoice().setAcoustics(on);
                    }
                }
            )
            .release();
    }
    if (auto* list = current.find<Dropdown>(shadowQuality)) {
        list->onSelected
            .connect(
                *this,
                [this](int index) {
                    if (!m_refreshing && index >= 0) {
                        owner()->scene()->services().graphics().setShadowQuality(static_cast<ShadowQuality>(index));
                    }
                }
            )
            .release();
    }
    if (auto* slider = current.find<Slider>(renderScale)) {
        slider->setMinValue(kMinRenderScale);
        slider->setMaxValue(kMaxRenderScale);
        slider->setStep(kRenderScaleStep);
        slider->onValueChanged
            .connect(
                *this,
                [this](float value) {
                    if (!m_refreshing) {
                        owner()->scene()->services().graphics().setRenderScale(value);
                    }
                }
            )
            .release();
    }
    if (auto* list = current.find<Dropdown>(language)) {
        list->onSelected
            .connect(
                *this,
                [this](int index) {
                    const std::vector<std::string> codes = owner()->scene()->services().language().languages();
                    if (!m_refreshing && index >= 0 && index < static_cast<int>(codes.size())) {
                        owner()->scene()->services().language().set(codes[static_cast<std::size_t>(index)]);
                        // Подписи меню - на новом языке.
                        refresh();
                    }
                }
            )
            .release();
    }
}

void SettingsMenu::buildBindingRows()
{
    auto* container = owner()->scene()->find(bindings);
    if (!container) {
        return;
    }
    InputBindings& input = owner()->scene()->services().inputBindings();
    for (const InputAction& action : input.actions().actions) {
        // Действия интерфейса (фокус, нажатие в меню) игрок не переназначает.
        if (action.group == kUiInputGroup) {
            continue;
        }
        auto& row = container->addChild<HBox>(action.name);
        auto& title = row.addChild<Label>("Action");
        title.setText(std::string(kActionPrefix) + action.name);
        title.setTranslate(true);
        // Кнопки привязок разных действий встают столбцами.
        title.rectTransform().setMinSize(Vec2(kActionLabelWidth, 0.0f));
        for (std::size_t index = 0; index < action.bindings.size(); ++index) {
            auto& button = row.addChild<Button>("Binding " + std::to_string(index));
            m_bindingButtons.push_back({.action = action.name, .index = index, .button = button.id()});
            button.onPressed
                .connect(
                    *this,
                    [this, name = action.name, index] {
                        owner()->scene()->services().inputBindings().rebind(name, index);
                        refreshBindings();
                    }
                )
                .release();
        }
    }
}

void SettingsMenu::buildVolumeRows()
{
    auto* container = owner()->scene()->find(volumes);
    if (!container) {
        return;
    }
    std::vector<std::string> buses = volumeBuses;
    if (buses.empty()) {
        for (const AudioBus& bus : audioSettingsOf(owner()->scene()->services()).buses()) {
            buses.push_back(bus.name);
        }
    }
    for (const std::string& bus : buses) {
        auto& row = container->addChild<HBox>(bus);
        auto& title = row.addChild<Label>("Bus");
        title.setText(std::string(kBusPrefix) + bus);
        title.setTranslate(true);
        title.rectTransform().setMinSize(Vec2(kActionLabelWidth, 0.0f));
        auto& slider = row.addChild<Slider>("Volume");
        slider.setMinValue(0.0f);
        slider.setMaxValue(1.0f);
        slider.setStep(kVolumeStep);
        slider.rectTransform().setHorizontalExpand(true);
        m_volumeSliders.push_back({.bus = bus, .slider = slider.id()});
        slider.onValueChanged
            .connect(
                *this,
                [this, bus](float value) {
                    if (!m_refreshing) {
                        owner()->scene()->services().audioChoice().setVolume(bus, value);
                    }
                }
            )
            .release();
    }
}

void SettingsMenu::refreshBindings()
{
    const EngineServices& services = owner()->scene()->services();
    const InputBindings& input = services.inputBindings();
    const GamepadStyle style = services.input().gamepadStyle();
    for (const BindingButton& entry : m_bindingButtons) {
        auto* button = dynamic_cast<Button*>(owner()->scene()->find(entry.button));
        if (!button) {
            continue;
        }
        const RebindResult& result = input.result();
        if (input.waiting() && result.action == entry.action && result.index == entry.index) {
            button->setText(text(kPressKey));
            continue;
        }
        const std::vector<InputBinding> list = input.bindings(entry.action);
        const std::string control = entry.index < list.size() ? list[entry.index].control : std::string();
        button->setText(control.empty() ? text(kNoBinding) : controlLabel(control, style));
    }
    if (auto* label = owner()->scene()->find<Label>(status)) {
        const RebindResult& result = input.result();
        if (result.status == RebindStatus::Waiting) {
            label->setText(text(kPressKey));
        } else if (result.status == RebindStatus::Refused) {
            const std::string taken = text(std::string(kActionPrefix) + result.conflict);
            std::string message = text(kTakenBy);
            if (const auto place = message.find("{}"); place != std::string::npos) {
                message.replace(place, 2, taken);
            }
            label->setText(message);
        } else {
            label->setText({});
        }
    }
    m_shownRevision = input.revision();
    m_shownStatus = input.result().status;
}

void SettingsMenu::refresh()
{
    m_refreshing = true;
    Scene& current = *owner()->scene();
    const EngineServices& services = current.services();
    const Display& display = services.display();
    const GraphicsSettings& project = graphicsSettingsOf(services);
    const GraphicsChoice& graphics = services.graphics();
    const auto translate = [this](const std::string& key) {
        return text(key);
    };
    if (auto* list = current.find<Dropdown>(resolution)) {
        const auto& all = display.resolutions();
        std::vector<std::string> items;
        for (const Resolution& each : all) {
            items.push_back(resolutionText(each));
        }
        list->setItems(std::move(items));
        const auto found = std::ranges::find(all, display.resolution(displaySettingsOf(services)));
        list->setSelected(found != all.end() ? static_cast<int>(found - all.begin()) : -1);
    }
    if (auto* list = current.find<Dropdown>(windowMode)) {
        list->setItems(enumTexts<WindowMode>(translate));
        list->setSelected(static_cast<int>(display.windowMode(displaySettingsOf(services))));
    }
    if (auto* box = current.find<CheckBox>(vsync)) {
        box->setToggled(display.vsync(project.vsync));
    }
    if (auto* box = current.find<CheckBox>(shadows)) {
        box->setToggled(graphics.shadows(project));
    }
    if (auto* list = current.find<Dropdown>(shadowQuality)) {
        list->setItems(enumTexts<ShadowQuality>(translate));
        list->setSelected(static_cast<int>(graphics.shadowQuality()));
    }
    if (auto* slider = current.find<Slider>(renderScale)) {
        slider->setValue(graphics.renderScale(project));
    }
    if (auto* list = current.find<Dropdown>(language)) {
        const GameLanguage& game = services.language();
        const std::vector<std::string> codes = game.languages();
        std::vector<std::string> items;
        for (const std::string& code : codes) {
            const std::string name = game.translateIn(code, kLanguageName);
            items.push_back(name.empty() ? code : name);
        }
        list->setItems(std::move(items));
        const auto found = std::ranges::find(codes, game.current());
        list->setSelected(found != codes.end() ? static_cast<int>(found - codes.begin()) : -1);
    }
    const AudioSettings& audio = audioSettingsOf(services);
    if (auto* box = current.find<CheckBox>(headphones)) {
        box->setToggled(services.audioChoice().headphones(audio.binaural()));
    }
    if (auto* box = current.find<CheckBox>(acoustics)) {
        box->setToggled(services.audioChoice().acoustics());
    }
    for (const VolumeSlider& entry : m_volumeSliders) {
        if (auto* slider = current.find<Slider>(NodeRef{entry.slider})) {
            const AudioBus* bus = audio.bus(entry.bus);
            slider->setValue(services.audioChoice().chosenVolume(entry.bus).value_or(bus ? bus->volume : 1.0f));
        }
    }
    refreshBindings();
    m_refreshing = false;
}

void SettingsMenu::resetAll()
{
    const EngineServices& services = owner()->scene()->services();
    services.display().reset();
    services.graphics().reset();
    services.audioChoice().reset();
    services.language().reset();
    services.inputBindings().resetAll();
    refresh();
}

void SettingsMenu::onUpdate(float /*deltaSeconds*/)
{
    const InputBindings& input = owner()->scene()->services().inputBindings();
    if (input.revision() != m_shownRevision || input.result().status != m_shownStatus) {
        refreshBindings();
    }
}

} // namespace yqlora
