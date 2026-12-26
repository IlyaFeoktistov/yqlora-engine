#include "yqlora/ai/BehaviorTreeFile.hpp"

#include "yqlora/core/FileFormat.hpp"
#include "yqlora/core/JsonFile.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/resource/ResourceReferences.hpp"

#include <array>
#include <utility>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr int kFirstBehaviorTreeVersion = 1;
constexpr std::array<Migration, 0> kBehaviorTreeMigrations{};
constexpr FileFormat kBehaviorTreeFormat{"BehaviorTree", kFirstBehaviorTreeVersion, kBehaviorTreeMigrations};
constexpr std::array<std::string_view, 1> kExtensions{kBehaviorTreeFileExtension};
constexpr const char* kKeysKey = "keys";
constexpr const char* kRootKey = "root";
constexpr const char* kNameKey = "name";
constexpr const char* kTypeKey = "type";
constexpr const char* kValueKey = "value";
constexpr const char* kFieldsKey = "fields";
constexpr const char* kChildrenKey = "children";

std::optional<BlackboardKey> keyFromJson(const Json& item, std::string& error)
{
    const auto name = item.is_object() ? item.find(kNameKey) : item.end();
    if (!item.is_object() || name == item.end() || !name->is_string()) {
        error = "a blackboard key has no name";

        return std::nullopt;
    }
    BlackboardKey key;
    key.name = name->get<std::string>();
    const auto typeName = item.find(kTypeKey);
    const BlackboardKeyType* known = typeName != item.end() && typeName->is_string()
                                         ? findBlackboardKeyType(typeName->get<std::string>())
                                         : nullptr;
    if (!known) {
        error = "the blackboard key '" + key.name + "' has no known type";

        return std::nullopt;
    }
    key.value = defaultPropertyValue(known->type);
    if (const auto value = item.find(kValueKey); value != item.end()) {
        auto read = valueFromJson(*value, Property::field(key.name, known->type));
        if (!read) {
            error = "the value of the blackboard key '" + key.name + "' has a wrong type";

            return std::nullopt;
        }
        key.value = std::move(*read);
    }

    return key;
}

Json keyToJson(const BlackboardKey& key)
{
    const PropertyType type = propertyTypeOf(key.value);
    const BlackboardKeyType* known = findBlackboardKeyType(type);

    return Json{
        {kNameKey, key.name},
        {kTypeKey, known ? std::string(known->name) : std::string()},
        {kValueKey, valueToJson(Property::field(key.name, type), key.value)},
    };
}

std::optional<BehaviorNodeData> nodeFromJson(const Json& item, std::string& error)
{
    const auto type = item.is_object() ? item.find(kTypeKey) : item.end();
    if (!item.is_object() || type == item.end() || !type->is_string()) {
        error = "a node has no type";

        return std::nullopt;
    }
    BehaviorNodeData node;
    node.type = type->get<std::string>();
    if (const auto fields = item.find(kFieldsKey); fields != item.end()) {
        if (!fields->is_object()) {
            error = "the fields of '" + node.type + "' are not an object";

            return std::nullopt;
        }
        node.fields = fields->dump();
    }
    if (const auto children = item.find(kChildrenKey); children != item.end()) {
        if (!children->is_array()) {
            error = "the children of '" + node.type + "' are not a list";

            return std::nullopt;
        }
        for (const Json& childItem : *children) {
            auto child = nodeFromJson(childItem, error);
            if (!child) {
                return std::nullopt;
            }
            node.children.push_back(std::move(*child));
        }
    }

    return node;
}

Json nodeToJson(const BehaviorNodeData& node)
{
    Json fields = Json::parse(node.fields, nullptr, false);
    Json item{{kTypeKey, node.type}, {kFieldsKey, fields.is_object() ? fields : Json::object()}};
    if (!node.children.empty()) {
        Json children = Json::array();
        for (const BehaviorNodeData& child : node.children) {
            children.push_back(nodeToJson(child));
        }
        item[kChildrenKey] = std::move(children);
    }

    return item;
}

// Ресурсы в полях узла и его детей; поля узла неизвестного типа не читаются.
void nodeReferences(const BehaviorNodeData& node, const TypeRegistry& registry, std::vector<ResourceId>& out)
{
    const TypeInfo* type = registry.find(node.type);
    const Json fields = Json::parse(node.fields, nullptr, false);
    if (type && fields.is_object()) {
        for (const Property* property : registry.properties(*type)) {
            const Json* found = findPropertyJson(fields, *property);
            if (const auto value = found ? valueFromJson(*found, *property) : std::nullopt) {
                collectResourceIds(*value, out);
            }
        }
    }
    for (const BehaviorNodeData& child : node.children) {
        nodeReferences(child, registry, out);
    }
}

} // namespace

void behaviorTreeReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    const auto& tree = *static_cast<const BehaviorTreeData*>(data);
    if (tree.root) {
        nodeReferences(*tree.root, context.registry, out);
    }
}

std::optional<BehaviorTreeData> behaviorTreeFromJson(const Json& document, std::string& error)
{
    if (!document.is_object()) {
        error = "not a JSON object";

        return std::nullopt;
    }
    Json migrated = document;
    if (!kBehaviorTreeFormat.migrate(migrated)) {
        error = "the format version is not supported";

        return std::nullopt;
    }
    BehaviorTreeData tree;
    if (const auto keys = migrated.find(kKeysKey); keys != migrated.end()) {
        if (!keys->is_array()) {
            error = "keys are not a list";

            return std::nullopt;
        }
        for (const Json& item : *keys) {
            auto key = keyFromJson(item, error);
            if (!key) {
                return std::nullopt;
            }
            tree.keys.push_back(std::move(*key));
        }
    }
    if (const auto root = migrated.find(kRootKey); root != migrated.end() && !root->is_null()) {
        auto node = nodeFromJson(*root, error);
        if (!node) {
            return std::nullopt;
        }
        tree.root = std::move(*node);
    }

    return tree;
}

Json behaviorTreeToJson(const BehaviorTreeData& tree)
{
    Json keys = Json::array();
    for (const BlackboardKey& key : tree.keys) {
        keys.push_back(keyToJson(key));
    }
    Json document{{kKeysKey, std::move(keys)}, {kRootKey, tree.root ? nodeToJson(*tree.root) : Json()}};
    kBehaviorTreeFormat.stamp(document);

    return document;
}

bool writeBehaviorTreeFile(const std::filesystem::path& file, const BehaviorTreeData& tree)
{
    return writeJsonFile(file, behaviorTreeToJson(tree));
}

std::span<const std::string_view> BehaviorTreeLoader::extensions() const
{
    return kExtensions;
}

std::string_view BehaviorTreeLoader::kind() const
{
    return BehaviorTreeData::kResourceKind;
}

LoadResult BehaviorTreeLoader::load(const LoadRequest& request) const
{
    const auto json = parseJson(request.bytes);
    if (!json) {
        return loadError("the file is not readable JSON");
    }
    std::string error;
    auto tree = behaviorTreeFromJson(*json, error);
    if (!tree) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*tree)));

    return result;
}

} // namespace yqlora
