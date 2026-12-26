#include "yqlora/editor/PropertyValues.hpp"
#include "yqlora/ai/BehaviorNode.hpp"

#include "yqlora/project/SettingsSection.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/Node.hpp"

#include <algorithm>

namespace yqlora::editor {

namespace {

// Условие shownWhen по перечислению condition со значением value; без
// перечисления или с неизвестным значением не скрывает.
bool shownByCondition(const PropertyAttributes& attributes, const Property* condition, const PropertyValue& value)
{
    if (!condition || condition->type() != PropertyType::Enum) {
        return true;
    }
    const auto* chosen = std::get_if<EnumValue>(&value);
    const auto& names = condition->enumNames();
    if (!chosen || chosen->value < 0 || static_cast<std::size_t>(chosen->value) >= names.size()) {
        return true;
    }

    return std::ranges::find(attributes.shownWhen->values, names[static_cast<std::size_t>(chosen->value)])
           != attributes.shownWhen->values.end();
}

template <typename Object>
bool shownOn(const TypeRegistry& registry, const TypeInfo& type, const Object& object, const Property& property)
{
    const PropertyAttributes& attributes = property.attributes();
    if (!attributes.shown) {
        return false;
    }
    if (!attributes.shownWhen) {
        return true;
    }
    const auto properties = registry.properties(type);
    const auto it = std::ranges::find(properties, attributes.shownWhen->property, &Property::name);
    if (it == properties.end()) {
        return true;
    }

    return shownByCondition(attributes, *it, (*it)->get(object));
}

} // namespace

bool recordFieldShown(const Property& record, const RecordValue& value, std::size_t index)
{
    const auto& fields = record.fields();
    if (index >= fields.size()) {
        return false;
    }
    const PropertyAttributes& attributes = fields[index].attributes();
    if (!attributes.shown) {
        return false;
    }
    if (!attributes.shownWhen) {
        return true;
    }
    const auto it = std::ranges::find(fields, attributes.shownWhen->property, &Property::name);
    const auto at = static_cast<std::size_t>(it - fields.begin());
    if (it == fields.end() || at >= value.fields.size()) {
        return true;
    }

    return shownByCondition(attributes, &*it, value.fields[at]);
}

bool propertyShown(const TypeRegistry& registry, const TypeInfo& type, const Node& node, const Property& property)
{
    return shownOn(registry, type, node, property);
}

bool propertyShown(
    const TypeRegistry& registry,
    const TypeInfo& type,
    const Component& component,
    const Property& property
)
{
    return shownOn(registry, type, component, property);
}

std::string propertyLockedBy(const Component& component, const Property& property)
{
    const auto* renderer = dynamic_cast<const MeshRenderer*>(&component);
    if (renderer && property.name() == kMeshProperty && renderer->runtimeMesh().id != 0) {
        return renderer->runtimeMeshOwner();
    }

    return {};
}

bool propertyShown(
    const TypeRegistry& registry,
    const TypeInfo& type,
    const SettingsSection& section,
    const Property& property
)
{
    return shownOn(registry, type, section, property);
}

std::optional<PropertyValue> defaultValue(const TypeRegistry& registry, const Node& node, const Property& property)
{
    const TypeInfo* type = registry.find(node.typeName());
    const auto fresh = type ? type->createNode() : nullptr;

    return fresh ? std::optional(property.get(*fresh)) : std::nullopt;
}

std::optional<PropertyValue> defaultValue(
    const TypeRegistry& registry,
    const Component& component,
    const Property& property
)
{
    const TypeInfo* type = registry.find(component.typeName());
    if (!type) {
        return std::nullopt;
    }
    if (const auto fresh = type->createComponent()) {
        return property.get(*fresh);
    }
    const Node* owner = component.owner();
    const TypeInfo* ownerType = owner ? registry.find(owner->typeName()) : nullptr;
    const auto freshOwner = ownerType ? ownerType->createNode() : nullptr;
    if (!freshOwner) {
        return std::nullopt;
    }
    const auto& components = freshOwner->components();
    const auto it = std::ranges::find_if(components, [&](const auto& candidate) {
        return candidate->typeName() == component.typeName();
    });

    return it != components.end() ? std::optional(property.get(**it)) : std::nullopt;
}

std::optional<PropertyValue> defaultValue(
    const TypeRegistry& registry,
    const SettingsSection& section,
    const Property& property
)
{
    const TypeInfo* type = registry.find(section.typeName());
    const auto fresh = type ? type->createSettings() : nullptr;

    return fresh ? std::optional(property.get(*fresh)) : std::nullopt;
}

std::optional<PropertyValue> defaultValue(
    const TypeRegistry& registry,
    const BehaviorNode& node,
    const Property& property
)
{
    const TypeInfo* type = registry.find(node.typeName());
    const auto fresh = type ? type->createBehaviorNode() : nullptr;

    return fresh ? std::optional(property.get(*fresh)) : std::nullopt;
}

bool propertyShown(
    const TypeRegistry& registry,
    const TypeInfo& type,
    const BehaviorNode& node,
    const Property& property
)
{
    return shownOn(registry, type, node, property);
}

std::string valueToText(const Property& property, const PropertyValue& value)
{
    return valueToJson(property, value).dump();
}

std::optional<PropertyValue> valueFromText(const Property& property, std::string_view text)
{
    const auto json = nlohmann::json::parse(text, nullptr, false);
    // В строку годится и обычный текст из другой программы, без кавычек JSON.
    if (property.type() == PropertyType::String && !json.is_string()) {
        return PropertyValue{std::string(text)};
    }
    if (json.is_discarded()) {
        return std::nullopt;
    }

    return valueFromJson(json, property);
}

std::string numberToText(float value)
{
    return nlohmann::json(value).dump();
}

std::optional<float> numberFromText(std::string_view text)
{
    const auto json = nlohmann::json::parse(text, nullptr, false);

    return json.is_number() ? std::optional(json.get<float>()) : std::nullopt;
}

std::span<float> vectorComponents(PropertyValue& value)
{
    return std::visit(
        [](auto& v) -> std::span<float> {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, Vec2> || std::is_same_v<T, Vec3> || std::is_same_v<T, Vec4>) {
                return {&v.x, static_cast<std::size_t>(T::length())};
            } else {
                return {};
            }
        },
        value
    );
}

} // namespace yqlora::editor
