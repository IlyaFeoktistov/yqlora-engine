#include "yqlora/ai/BehaviorTree.hpp"

#include "yqlora/ai/Blackboard.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr std::array kBlackboardKeyTypes{
    BlackboardKeyType{PropertyType::Bool, "Bool"},
    BlackboardKeyType{PropertyType::Int, "Int"},
    BlackboardKeyType{PropertyType::Float, "Float"},
    BlackboardKeyType{PropertyType::String, "String"},
    BlackboardKeyType{PropertyType::Vector3, "Vector3"},
    BlackboardKeyType{PropertyType::Node, "Node"},
};

// Узел, тип которого реестр не знает: в файле он остаётся, а в работе не
// удаётся, чтобы ветка с ним не делала вид, что сделала своё.
class MissingBehaviorNode final : public BehaviorLeaf {
public:
    explicit MissingBehaviorNode(std::string type)
        : m_type(std::move(type))
    {
    }

    std::string_view typeName() const override
    {
        return m_type;
    }

protected:
    BehaviorStatus tick(BehaviorContext& /*context*/) override
    {
        if (!m_reported) {
            m_reported = true;
            log::warn("Behaviour node type '{}' is unknown: the node fails", m_type);
        }

        return BehaviorStatus::Failure;
    }

private:
    std::string m_type;
    bool m_reported = false;
};

bool childCountFits(BehaviorShape shape, std::size_t count)
{
    switch (shape) {
    case BehaviorShape::Leaf: return count == 0;
    case BehaviorShape::Decorator: return count == 1;
    case BehaviorShape::Composite: return count >= 1;
    }

    return false;
}

std::string_view childCountRule(BehaviorShape shape)
{
    switch (shape) {
    case BehaviorShape::Leaf: return "no children";
    case BehaviorShape::Decorator: return "one child";
    case BehaviorShape::Composite: return "at least one child";
    }

    return {};
}

} // namespace

// Друг BehaviorNode: ставит узлам детей.
struct BehaviorTreeBuilder {
    const TypeRegistry& registry;
    const std::set<std::string, std::less<>>& keys;
    std::string& error;

    std::unique_ptr<BehaviorNode> build(const BehaviorNodeData& data)
    {
        const TypeInfo* type = registry.find(data.type);
        if (!type) {
            return std::make_unique<MissingBehaviorNode>(data.type);
        }
        if (type->kind() != TypeKind::BehaviorNode || !type->creatable()) {
            error = "'" + data.type + "' is not a behaviour node";

            return nullptr;
        }
        std::unique_ptr<BehaviorNode> node = type->createBehaviorNode();
        if (!readFields(*type, *node, data)) {
            return nullptr;
        }
        if (!childCountFits(node->shape(), data.children.size())) {
            error = "'" + data.type + "' takes " + std::string(childCountRule(node->shape())) + ", has "
                    + std::to_string(data.children.size());

            return nullptr;
        }
        std::vector<std::unique_ptr<BehaviorNode>> children;
        for (const BehaviorNodeData& childData : data.children) {
            auto child = build(childData);
            if (!child) {
                return nullptr;
            }
            children.push_back(std::move(child));
        }
        node->m_children = std::move(children);

        return node;
    }

    bool readFields(const TypeInfo& type, BehaviorNode& node, const BehaviorNodeData& data)
    {
        const Json fields = Json::parse(data.fields, nullptr, false);
        if (!fields.is_object()) {
            error = "the fields of '" + data.type + "' are not a JSON object";

            return false;
        }
        for (const Property* property : registry.properties(type)) {
            const Json* found = findPropertyJson(fields, *property);
            if (!found) {
                continue;
            }
            const auto value = valueFromJson(*found, *property);
            if (!value) {
                error = "the field '" + property->name() + "' of '" + data.type + "' has a wrong value";

                return false;
            }
            property->set(node, *value);
            if (property->hint() != PropertyHint::BlackboardKey) {
                continue;
            }
            const auto* key = std::get_if<std::string>(&*value);
            if (key && !key->empty() && !keys.contains(*key)) {
                error = "'" + data.type + "' reads the key '" + *key + "' that the tree does not declare";

                return false;
            }
        }

        return true;
    }
};

std::span<const BlackboardKeyType> blackboardKeyTypes()
{
    return kBlackboardKeyTypes;
}

const BlackboardKeyType* findBlackboardKeyType(PropertyType type)
{
    const auto found = std::ranges::find(kBlackboardKeyTypes, type, &BlackboardKeyType::type);

    return found != kBlackboardKeyTypes.end() ? &*found : nullptr;
}

const BlackboardKeyType* findBlackboardKeyType(std::string_view name)
{
    const auto found = std::ranges::find(kBlackboardKeyTypes, name, &BlackboardKeyType::name);

    return found != kBlackboardKeyTypes.end() ? &*found : nullptr;
}

BehaviorNodeData behaviorNodeData(
    const TypeRegistry& registry,
    const BehaviorNode& node,
    std::vector<BehaviorNodeData> children
)
{
    BehaviorNodeData data;
    data.type = std::string(node.typeName());
    if (const TypeInfo* type = registry.find(node.typeName())) {
        data.fields = propertiesToJson(registry, *type, node).dump();
    }
    data.children = std::move(children);

    return data;
}

std::unique_ptr<BehaviorNode> behaviorNodeObject(const TypeRegistry& registry, const BehaviorNodeData& data)
{
    const TypeInfo* type = registry.find(data.type);
    if (!type || type->kind() != TypeKind::BehaviorNode) {
        return nullptr;
    }
    std::unique_ptr<BehaviorNode> node = type->createBehaviorNode();
    if (node) {
        propertiesFromJson(registry, *type, *node, Json::parse(data.fields, nullptr, false));
    }

    return node;
}

void declareBlackboardKeys(Blackboard& blackboard, const BehaviorTreeData& tree)
{
    blackboard.clear();
    for (const BlackboardKey& key : tree.keys) {
        blackboard.declare(key.name, key.value);
    }
}

std::unique_ptr<BehaviorNode> buildBehaviorTree(
    const TypeRegistry& registry,
    const BehaviorTreeData& tree,
    std::string& error
)
{
    std::set<std::string, std::less<>> keys;
    for (const BlackboardKey& key : tree.keys) {
        if (key.name.empty()) {
            error = "a blackboard key has no name";

            return nullptr;
        }
        if (!findBlackboardKeyType(propertyTypeOf(key.value))) {
            error = "the blackboard key '" + key.name + "' has a type a blackboard does not hold";

            return nullptr;
        }
        if (!keys.insert(key.name).second) {
            error = "the blackboard key '" + key.name + "' is declared twice";

            return nullptr;
        }
    }
    if (!tree.root) {
        error = "the tree has no root";

        return nullptr;
    }
    BehaviorTreeBuilder builder{registry, keys, error};

    return builder.build(*tree.root);
}

} // namespace yqlora
