#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/input/InputBindings.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace yqlora {

// Готовое меню настроек: связывает элементы интерфейса, заданные ссылками,
// с выбором игрока - экраном (display()), графикой (graphics()), языком
// (language()), громкостями шин (audioChoice()) и привязками ввода
// (inputBindings()). Заполняет списки,
// показывает текущие значения, правка элемента применяется сразу и
// сохраняется. Любая ссылка может быть пустой: такой настройки в меню нет.
// bindings - контейнер (VBox), в который меню само ставит строки действий с
// кнопкой на каждую привязку: нажатие ждёт новую клавишу. volumes - так же
// строки громкостей: подпись шины (ключ перевода "bus.<имя>") и ползунок.
class YQLORA_API SettingsMenu final : public Component {
public:
    YQLORA_TYPE(SettingsMenu, Component)

    NodeRef resolution;    // Dropdown
    NodeRef windowMode;    // Dropdown
    NodeRef vsync;         // CheckBox
    NodeRef shadows;       // CheckBox
    NodeRef shadowQuality; // Dropdown
    NodeRef renderScale;   // Slider
    NodeRef language;      // Dropdown
    NodeRef bindings;      // контейнер строк привязок
    NodeRef volumes;       // контейнер строк громкостей шин
    NodeRef headphones;    // CheckBox: наушники (HRTF) или колонки
    NodeRef acoustics;     // CheckBox: звук мест (отзвук и обход препятствий)
    // Какие шины в строках громкостей, по порядку; пусто - все шины раздела Audio.
    std::vector<std::string> volumeBuses;
    NodeRef status; // Label: "Нажмите клавишу", "Занято: Прыжок"

    // Показать в элементах текущие значения.
    void refresh();
    // Вернуть всё к проекту: экран, графику, громкости, язык и привязки.
    void resetAll();

protected:
    void onStart() override;
    void onUpdate(float deltaSeconds) override;

private:
    struct BindingButton {
        std::string action;
        std::size_t index = 0;
        NodeId button = 0;
    };

    void connectControls();
    void buildBindingRows();
    void buildVolumeRows();
    void refreshBindings();
    // Текст игры по ключу (перевод игры, затем движка).
    std::string text(std::string_view key) const;

    std::vector<BindingButton> m_bindingButtons;
    // Ползунки громкостей и их шины.
    struct VolumeSlider {
        std::string bus;
        NodeId slider = 0;
    };

    std::vector<VolumeSlider> m_volumeSliders;
    // Что уже показано в строках привязок: ревизия выбора и состояние ожидания.
    std::uint64_t m_shownRevision = 0;
    RebindStatus m_shownStatus = RebindStatus::None;
    bool m_refreshing = false;
};

} // namespace yqlora
