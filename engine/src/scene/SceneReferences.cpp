#include "yqlora/reflection/PropertyJson.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceReferences.hpp"
#include "yqlora/scene/PrefabExpansion.hpp"
#include "yqlora/scene/SceneBranches.hpp"
#include "yqlora/scene/SceneFileKeys.hpp"

#include <string>

namespace yqlora {

namespace {

using Json = nlohmann::json;
namespace keys = scene_keys;

// Ссылки в свойствах узла или компонента по описанию его типа. Свойства
// типа, которого нет в реестре, не прочитать: в игре их тоже не будет.
void objectReferences(const Json& object, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    const TypeInfo* type = context.registry.find(object.value(keys::kType, std::string()));
    const auto properties = object.find(keys::kProperties);
    if (!type || properties == object.end() || !properties->is_object()) {
        return;
    }
    for (const Property* property : context.registry.properties(*type)) {
        const Json* json = findPropertyJson(*properties, *property);
        if (const auto value = json ? valueFromJson(*json, *property) : std::nullopt) {
            collectResourceIds(*value, out);
        }
    }
}

// Массив по ключу; пустой, если его нет.
const Json& arrayAt(const Json& object, const char* key)
{
    static const Json kEmpty = Json::array();
    const auto it = object.find(key);

    return it != object.end() && it->is_array() ? *it : kEmpty;
}

void branchReferences(const Json& node, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    objectReferences(node, context, out);
    for (const Json& component : arrayAt(node, keys::kComponents)) {
        objectReferences(component, context, out);
    }
    for (const Json& child : arrayAt(node, keys::kChildren)) {
        branchReferences(child, context, out);
    }
}

// Экземпляры префабов разворачиваются, как при загрузке сцены: ссылки их
// переопределений видны только в развёрнутом дереве. Сами префабы - тоже
// ссылки, и те, что не развернулись: их нехватку скажет обход.
void treeReferences(const SceneTree& tree, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    if (tree.root.is_null()) {
        return;
    }
    const PrefabSources sources{context.cache, &context.resources, nullptr};
    std::vector<ResourceId> chain;
    std::vector<ResourceId> used;
    const auto resolved = resolvePrefabs(tree.root, sources, context.registry, chain, &used);
    out.insert(out.end(), used.begin(), used.end());
    if (resolved) {
        branchReferences(*resolved, context, out);
    }
}

} // namespace

void sceneReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    treeReferences(*static_cast<const SceneData*>(data), context, out);
}

void prefabReferences(const void* data, const ReferenceContext& context, std::vector<ResourceId>& out)
{
    treeReferences(*static_cast<const PrefabData*>(data), context, out);
}

} // namespace yqlora
