#pragma once

#include "yqlora/reflection/Property.hpp"

#include <span>
#include <string>

namespace yqlora {
struct AudioBus;
struct NavigationArea;
class ResourceDatabase;
class Scene;
class TypeRegistry;
struct InputAction;
} // namespace yqlora

namespace yqlora::editor {

// Значение перечисления по именам из свойства (Property::enumNames).
bool enumCombo(const Property& property, EnumValue& value);

// Имя типа компонента (PropertyHint::ComponentType): только типы, которые
// переопределяют фазы кадра. Выбранный виден всегда, даже если его модуль не
// загружен.
bool componentTypeCombo(std::string& value, const TypeRegistry& registry);

// Имя действия ввода (PropertyHint::InputActionName) из действий проекта или
// пусто. Имя, которого среди них нет, видно как есть: его могли удалить из
// настроек, а поле сохранило.
bool inputActionCombo(std::string& value, std::span<const InputAction> actions);

// Шина из шин проекта; имени, которого нет среди них, список не меняет.
bool audioBusCombo(std::string& value, std::span<const AudioBus> buses);

// Область навигации из областей проекта (PropertyHint::NavigationAreaName);
// пусто показывается как Walkable.
bool navigationAreaCombo(std::string& value, std::span<const NavigationArea> areas);

// Фракция из фракций проекта (PropertyHint::FactionName); пусто - без фракции.
bool factionCombo(std::string& value, std::span<const std::string> factions);

// Ключ доски из ключей дерева (PropertyHint::BlackboardKey); пусто - ключ не задан.
bool blackboardKeyCombo(std::string& value, std::span<const std::string> keys);

// Отношения фракций (PropertyHint::FactionMatrix) таблицей: клетка пары -
// выбор отношения; отношение по умолчанию строки в списке не оставляет.
bool factionMatrixField(ListValue& list, std::span<const std::string> factions);

// Группа действий ввода (PropertyHint::InputActionGroup): своё имя в поле
// или одна из групп действий проекта из списка рядом. Новая группа
// появляется в списке, как только её получило хоть одно действие.
bool inputActionGroupField(std::string& value, std::span<const InputAction> actions);

// Папка проекта: путь вписывается или выбирается из папок с ресурсами
// (resourceFolders). resources - nullptr без проекта: только ввод.
bool projectFolderField(std::string& value, const ResourceDatabase* resources);

} // namespace yqlora::editor
