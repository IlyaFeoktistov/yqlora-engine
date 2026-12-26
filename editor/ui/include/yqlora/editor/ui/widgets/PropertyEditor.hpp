#pragma once

#include "yqlora/editor/AnimationEditing.hpp"
#include "yqlora/reflection/Property.hpp"

#include <functional>
#include <span>

#include <string>

namespace yqlora {
struct AudioBus;
struct NavigationArea;

class Component;
class Input;
struct InputAction;
class Node;
class Renderer;
class ResourceCache;
class ResourceDatabase;
class Scene;
class SettingsSection;
class BehaviorNode;
class TypeRegistry;

} // namespace yqlora

namespace yqlora::editor {

class Pings;

struct EditorColors;
struct EditorMetrics;

struct PropertyResult {
    // Свойство само не меняется: его записывают командой, чтобы правку можно было отменить.
    bool changed = false;
    PropertyValue value;
    // Значение тянут мышью: на это время стоит включить перенос курсора
    // у края окна, чтобы тянуть можно было бесконечно.
    bool dragging = false;
};

// Строка таблицы инспектора: подпись слева, значение справа. Вид поля
// выбирается по типу свойства и его подсказке.
//
// Числа меняются перетаскиванием подписи (у векторов - подписей X, Y, Z),
// а в само поле можно вписать значение. При перетаскивании Shift ускоряет
// в 10 раз, Ctrl замедляет в 10 раз.
// Что виджету нужно кроме самого свойства.
struct PropertyEditorContext {
    const EditorColors& colors;
    const EditorMetrics& metrics;
    // Из неё выбирается узел для ссылки на узел.
    const Scene& scene;
    // Из него выбирается тип компонента (PropertyHint::ComponentType).
    const TypeRegistry& registry;
    // Ввод приложения: привязка действия задаётся нажатием (PropertyHint::InputControlName).
    const Input& input;
    // Действия ввода проекта (PropertyHint::InputActionName, InputActionGroup).
    std::span<const InputAction> inputActions;
    // Шины раздела Audio (PropertyHint::AudioBusName).
    std::span<const AudioBus> audioBuses;
    // Области раздела Navigation (PropertyHint::NavigationAreaName).
    std::span<const NavigationArea> navigationAreas;
    // Фракции раздела AI (PropertyHint::FactionName).
    std::span<const std::string> factions;
    // Ключи доски открытого дерева поведения (PropertyHint::BlackboardKey);
    // пусто - имя ключа вводится текстом.
    std::span<const std::string> blackboardKeys;
    // Ресурсы проекта для ссылок на ресурсы. nullptr, если проекта нет.
    const ResourceDatabase* resources = nullptr;
    // Загруженные ресурсы: вид файла для списков и данные для превью.
    ResourceCache& cache;
    // Превью текстур.
    Renderer& renderer;
    // Имена слоёв по номеру (LayerSettings). Пусто без проекта: слои показываются номерами.
    std::span<const std::string> layerNames;
    // Открыть раздел Layers настроек проекта: пункт "Изменить слои..." в
    // списках слоёв. Пусто - пункта нет.
    std::function<void()> editLayers;
    // Показать цель ссылки в дереве и в "Файлах"; nullptr - поля только выбирают.
    Pings* pings = nullptr;
    // Показать в инспекторе ресурс, которого нет в "Файлах" (встроенный):
    // щелчок по полю с ним. Пусто - не показывается.
    std::function<void(ResourceId)> showResource;
};

// Свойства объекта экземпляра префаба: переопределённые отмечены цветом
// подписи, а в меню строки есть "Вернуть к префабу" и "Применить к
// префабу". Действия только просят: экземпляр перестраивается, поэтому
// выполняет их панель после кадра.
struct PropertyOverrides {
    std::function<bool(const Property&)> overridden;
    std::function<void(const Property&)> revert;
    // Пусто - префаб только для чтения (модель).
    std::function<void(const Property&)> apply;
};

// Ключи анимации свойств объекта, пока панель "Анимация" правит
// анимацию, чьё дерево его содержит: ромб слева от подписи (залит - ключ в
// текущее время есть, контур - у свойства есть дорожка) ставит ключ, и
// пункт меню строки тоже.
struct PropertyKeys {
    // nullopt - свойство не анимируется.
    std::function<std::optional<KeyState>(const Property&)> state;
    std::function<void(const Property&)> add;
};

// overrides - nullptr у объектов не из экземпляров; keys - nullptr, если
// ключи ставить некуда.
PropertyResult drawProperty(
    const Property& property,
    Node& node,
    const PropertyEditorContext& context,
    const PropertyOverrides* overrides = nullptr,
    const PropertyKeys* keys = nullptr
);
PropertyResult drawProperty(
    const Property& property,
    Component& component,
    const PropertyEditorContext& context,
    const PropertyOverrides* overrides = nullptr,
    const PropertyKeys* keys = nullptr
);
PropertyResult drawProperty(const Property& property, SettingsSection& section, const PropertyEditorContext& context);
PropertyResult drawProperty(const Property& property, BehaviorNode& node, const PropertyEditorContext& context);

// Поля записи без объекта (данные ресурса, который сам запись, см.
// recordProperty) строками таблицы свойств, по строке на поле. В
// result.value - вся запись с правкой.
PropertyResult drawRecordFields(const Property& record, const RecordValue& value, const PropertyEditorContext& context);

// Подпись свойства: его displayName, иначе перевод ключа property.<имя>,
// а без перевода - имя с заглавной буквы.
std::string propertyLabel(const Property& property);

} // namespace yqlora::editor
