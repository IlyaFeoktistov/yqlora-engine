#include "yqlora/editor/BehaviorEditing.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/BehaviorLeaves.hpp"
#include "yqlora/ai/BehaviorNodes.hpp"
#include "yqlora/ai/BehaviorTreeFile.hpp"
#include "yqlora/core/Log.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/project/Project.hpp"
#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"

#include <algorithm>
#include <utility>

namespace yqlora::editor {

namespace {

using Json = nlohmann::json;

std::vector<BehaviorNodeData>* childrenOf(BehaviorTreeData& tree, const BehaviorPath& parent)
{
    BehaviorNodeData* node = findBehaviorNode(tree, parent);

    return node ? &node->children : nullptr;
}

bool startsWith(const BehaviorPath& path, const BehaviorPath& prefix)
{
    return path.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), path.begin());
}

void renameInNode(const TypeRegistry& registry, BehaviorNodeData& node, std::string_view from, const std::string& to)
{
    const TypeInfo* type = registry.find(node.type);
    Json fields = Json::parse(node.fields, nullptr, false);
    if (type && fields.is_object()) {
        bool changed = false;
        for (const Property* property : registry.properties(*type)) {
            const auto found = fields.find(property->name());
            if (property->hint() == PropertyHint::BlackboardKey && found != fields.end() && found->is_string()
                && found->get<std::string>() == from) {
                *found = to;
                changed = true;
            }
        }
        if (changed) {
            node.fields = fields.dump();
        }
    }
    for (BehaviorNodeData& child : node.children) {
        renameInNode(registry, child, from, to);
    }
}

void collectStates(const BehaviorNode& node, BehaviorPath& path, std::vector<BehaviorNodeState>& out)
{
    out.push_back({.path = path, .running = node.running(), .ticked = node.ticked(), .status = node.lastStatus()});
    const auto children = node.children();
    for (std::size_t index = 0; index < children.size(); ++index) {
        path.push_back(index);
        collectStates(*children[index], path, out);
        path.pop_back();
    }
}

} // namespace

BehaviorTreeData newBehaviorTree(const TypeRegistry& registry)
{
    BehaviorTreeData tree;
    tree.root = behaviorNodeData(registry, behavior::Sequence{}, {behaviorNodeData(registry, behavior::Wait{})});

    return tree;
}

BehaviorNodeData* findBehaviorNode(BehaviorTreeData& tree, const BehaviorPath& path)
{
    if (!tree.root) {
        return nullptr;
    }
    BehaviorNodeData* node = &*tree.root;
    for (const std::size_t index : path) {
        if (index >= node->children.size()) {
            return nullptr;
        }
        node = &node->children[index];
    }

    return node;
}

const BehaviorNodeData* findBehaviorNode(const BehaviorTreeData& tree, const BehaviorPath& path)
{
    return findBehaviorNode(const_cast<BehaviorTreeData&>(tree), path);
}

bool acceptsChild(const TypeRegistry& registry, const BehaviorNodeData& node)
{
    const auto object = behaviorNodeObject(registry, node);
    if (!object) {
        return false;
    }
    switch (object->shape()) {
    case BehaviorShape::Leaf: return false;
    case BehaviorShape::Decorator: return node.children.empty();
    case BehaviorShape::Composite: return true;
    }

    return false;
}

std::optional<BehaviorPath> insertBehaviorNode(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    const BehaviorPath& parent,
    std::size_t index,
    BehaviorNodeData node
)
{
    if (!tree.root) {
        if (!parent.empty()) {
            return std::nullopt;
        }
        tree.root = std::move(node);

        return BehaviorPath{};
    }
    BehaviorNodeData* target = findBehaviorNode(tree, parent);
    if (!target || !acceptsChild(registry, *target)) {
        return std::nullopt;
    }
    index = std::min(index, target->children.size());
    target->children.insert(target->children.begin() + static_cast<std::ptrdiff_t>(index), std::move(node));
    BehaviorPath path = parent;
    path.push_back(index);

    return path;
}

bool removeBehaviorNode(BehaviorTreeData& tree, const BehaviorPath& path)
{
    if (path.empty()) {
        const bool had = tree.root.has_value();
        tree.root.reset();

        return had;
    }
    const BehaviorPath parent(path.begin(), path.end() - 1);
    std::vector<BehaviorNodeData>* siblings = childrenOf(tree, parent);
    if (!siblings || path.back() >= siblings->size()) {
        return false;
    }
    siblings->erase(siblings->begin() + static_cast<std::ptrdiff_t>(path.back()));

    return true;
}

std::optional<BehaviorPath> moveBehaviorNode(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    const BehaviorPath& from,
    const BehaviorPath& parent,
    std::size_t index
)
{
    const BehaviorNodeData* moved = findBehaviorNode(tree, from);
    const BehaviorNodeData* target = findBehaviorNode(tree, parent);
    if (from.empty() || !moved || !target || startsWith(parent, from)) {
        return std::nullopt;
    }
    const BehaviorPath fromParent(from.begin(), from.end() - 1);
    const bool sameParent = fromParent == parent;
    // Декоратор, у которого уже есть этот ребёнок, его же и берёт обратно.
    if (!sameParent && !acceptsChild(registry, *target)) {
        return std::nullopt;
    }
    BehaviorNodeData node = *moved;
    BehaviorPath destination = parent;
    // Узел уходит раньше, чем встаёт: пути после него в том же родителе сдвигаются.
    if (fromParent.size() <= destination.size() && startsWith(destination, fromParent)
        && destination.size() > fromParent.size() && destination[fromParent.size()] > from.back()) {
        --destination[fromParent.size()];
    }
    if (sameParent && index > from.back()) {
        --index;
    }
    removeBehaviorNode(tree, from);
    BehaviorNodeData* newParent = findBehaviorNode(tree, destination);
    if (!newParent) {
        return std::nullopt;
    }
    index = std::min(index, newParent->children.size());
    newParent->children.insert(newParent->children.begin() + static_cast<std::ptrdiff_t>(index), std::move(node));
    destination.push_back(index);

    return destination;
}

bool renameBlackboardKey(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    std::string_view from,
    const std::string& to
)
{
    const auto key = std::ranges::find(tree.keys, from, &BlackboardKey::name);
    if (key == tree.keys.end() || to.empty()
        || std::ranges::find(tree.keys, to, &BlackboardKey::name) != tree.keys.end()) {
        return false;
    }
    key->name = to;
    if (tree.root) {
        renameInNode(registry, *tree.root, from, to);
    }

    return true;
}

std::vector<const TypeInfo*> behaviorNodeTypes(const TypeRegistry& registry)
{
    std::vector<const TypeInfo*> result;
    for (const auto& type : registry.types()) {
        if (type->kind() == TypeKind::BehaviorNode && type->creatable()) {
            result.push_back(type.get());
        }
    }

    return result;
}

bool behaviorNodeMissing(const TypeRegistry& registry, const BehaviorNodeData& node)
{
    const TypeInfo* type = registry.find(node.type);

    return !type || type->kind() != TypeKind::BehaviorNode;
}

std::vector<BehaviorNodeState> behaviorNodeStates(const BehaviorAgent& agent)
{
    std::vector<BehaviorNodeState> result;
    if (const BehaviorNode* root = agent.root()) {
        BehaviorPath path;
        collectStates(*root, path, result);
    }

    return result;
}

std::optional<BehaviorPath> runningBehaviorPath(const BehaviorAgent& agent)
{
    const BehaviorNode* node = agent.root();
    if (!node || !node->running()) {
        return std::nullopt;
    }
    BehaviorPath path;
    for (bool deeper = true; deeper;) {
        deeper = false;
        const auto children = node->children();
        for (std::size_t index = 0; index < children.size(); ++index) {
            if (children[index]->running()) {
                path.push_back(index);
                node = children[index].get();
                deeper = true;
                break;
            }
        }
    }

    return path;
}

void BehaviorEditing::open(ResourceId tree)
{
    if (tree != m_tree) {
        m_tree = tree;
        m_selection.reset();
    }
}

const BehaviorTreeData* BehaviorEditing::data() const
{
    return m_tree != 0 ? m_session.resources().find<BehaviorTreeData>(m_tree) : nullptr;
}

bool BehaviorEditing::change(const std::function<void(BehaviorTreeData&)>& edit, bool mergeable)
{
    const BehaviorTreeData* current = data();
    const auto& project = m_session.project();
    if (!current || !project || !project->resources().path(m_tree)) {
        return false;
    }
    BehaviorTreeData changed = *current;
    edit(changed);
    if (changed == *current) {
        return false;
    }

    return m_session.execute(std::make_unique<BehaviorChangeCommand>(m_tree, *current, std::move(changed), mergeable));
}

bool BehaviorEditing::setField(
    const BehaviorPath& path,
    std::string_view field,
    const PropertyValue& value,
    bool mergeable
)
{
    const BehaviorTreeData* current = data();
    const BehaviorNodeData* node = current ? findBehaviorNode(*current, path) : nullptr;
    const TypeRegistry& registry = m_session.registry();
    auto object = node ? behaviorNodeObject(registry, *node) : nullptr;
    const TypeInfo* type = object ? registry.find(node->type) : nullptr;
    if (!type) {
        return false;
    }
    const auto properties = registry.properties(*type);
    const auto property = std::ranges::find(properties, field, &Property::name);
    if (property == properties.end() || !(*property)->set(*object, value)) {
        return false;
    }
    const std::string fields = behaviorNodeData(registry, *object).fields;

    return change(
        [&](BehaviorTreeData& tree) {
            if (BehaviorNodeData* edited = findBehaviorNode(tree, path)) {
                edited->fields = fields;
            }
        },
        mergeable
    );
}

bool BehaviorEditing::replace(ResourceId id, const BehaviorTreeData& data)
{
    ResourceCache& cache = m_session.resources();
    if (!m_saved.contains(id)) {
        const BehaviorTreeData* current = cache.find<BehaviorTreeData>(id);
        if (!current) {
            return false;
        }
        m_saved.emplace(id, *current);
    }

    return cache.replace(id, data);
}

bool BehaviorEditing::modified() const
{
    return std::ranges::any_of(m_saved, [&](const auto& entry) {
        const BehaviorTreeData* current = m_session.resources().find<BehaviorTreeData>(entry.first);

        return current && *current != entry.second;
    });
}

bool BehaviorEditing::save()
{
    const auto& project = m_session.project();
    if (!project) {
        return false;
    }
    bool written = true;
    for (auto& [id, saved] : m_saved) {
        const BehaviorTreeData* current = m_session.resources().find<BehaviorTreeData>(id);
        if (!current || *current == saved) {
            continue;
        }
        const auto path = project->resources().path(id);
        if (!path || !writeBehaviorTreeFile(project->directory() / *path, *current)) {
            log::error("Behaviour tree '{}' is not written", path ? path->generic_string() : std::to_string(id));
            written = false;
            continue;
        }
        saved = *current;
    }

    return written;
}

void BehaviorEditing::clear()
{
    m_saved.clear();
    m_selection.reset();
    m_tree = 0;
}

BehaviorChangeCommand::BehaviorChangeCommand(
    ResourceId tree,
    BehaviorTreeData before,
    BehaviorTreeData after,
    bool mergeable
)
    : m_tree(tree)
    , m_before(std::move(before))
    , m_after(std::move(after))
    , m_mergeable(mergeable)
{
}

bool BehaviorChangeCommand::apply(EditorSession& session)
{
    return session.behaviorEditing().replace(m_tree, m_after);
}

void BehaviorChangeCommand::revert(EditorSession& session)
{
    session.behaviorEditing().replace(m_tree, m_before);
}

bool BehaviorChangeCommand::merge(const Command& next)
{
    const auto* other = dynamic_cast<const BehaviorChangeCommand*>(&next);
    if (!other || !m_mergeable || !other->m_mergeable || other->m_tree != m_tree) {
        return false;
    }
    m_after = other->m_after;

    return true;
}

} // namespace yqlora::editor
