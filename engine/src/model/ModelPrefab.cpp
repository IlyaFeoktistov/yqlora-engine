#include "yqlora/model/ModelPrefab.hpp"

#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/core/JsonId.hpp"
#include "yqlora/core/StableHash.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/MeshRenderer.hpp"
#include "yqlora/render/MeshSkin.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/resource/ResourceLoader.hpp"
#include "yqlora/scene/Node3D.hpp"
#include "yqlora/scene/ObjectId.hpp"
#include "yqlora/scene/SceneBranches.hpp"
#include "yqlora/scene/SceneFileKeys.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace yqlora {

namespace {

using Json = nlohmann::json;

constexpr const char* kUnnamedMesh = "Mesh";
// Ключ корня модели: узла файла с таким ключом нет (у них вид "node:").
constexpr const char* kRootKey = "root";
constexpr std::string_view kNodeKind = "node";
using scene_keys::kChildren;
using scene_keys::kComponents;
using scene_keys::kId;
using scene_keys::kType;

// Слоты меша mesh модели model: подмеш получает вложенный материал, которым
// он покрашен в файле. Без материала или без его ID в .meta (проект только для
// чтения) слот пуст; пустые слоты в конце не пишутся.
std::vector<ResourceRef> modelSlots(
    ResourceId mesh,
    const ModelData& model,
    const std::map<std::string, ResourceId>& subresources,
    ResourceCache& cache
)
{
    std::vector<ResourceRef> slots;
    const MeshData* data = cache.find<MeshData>(mesh);
    if (!data) {
        return slots;
    }
    for (const SubMesh& submesh : data->submeshes) {
        ResourceRef material;
        const auto index = submesh.sourceMaterial;
        if (index && *index >= 0 && static_cast<std::size_t>(*index) < model.materials.size()) {
            if (const auto found = subresources.find(model.materials[*index]); found != subresources.end()) {
                material.id = found->second;
            }
        }
        slots.push_back(material);
    }
    while (!slots.empty() && slots.back().id == 0) {
        slots.pop_back();
    }

    return slots;
}

// Узел с мешем mesh; model - модель, в которой меш лежит (nullptr - не из модели).
void addMeshRenderer(
    Node3D& node,
    ResourceId mesh,
    const ModelData* model,
    const std::map<std::string, ResourceId>& subresources,
    ResourceCache& cache
)
{
    MeshRenderer& renderer = node.addComponent<MeshRenderer>();
    renderer.setMesh(ResourceRef{mesh});
    if (model) {
        renderer.setMaterials(modelSlots(mesh, *model, subresources, cache));
    }
}

// ID узла ветки модели по его ключу: тот же, что ставит assignStableIds,
// поэтому ссылки на узлы модели (кости скина) известны до записи ветки.
NodeId modelNodeId(const std::string& key)
{
    const std::uint64_t id = stableHash(key);

    return id != 0 ? id : 1;
}

// Ключи узлов модели по их индексу в файле, тем же обходом, что строит
// дерево (узел, затем дети по порядку): так кость знает ID своего узла
// раньше, чем до неё дойдёт обход.
void collectNodeKeys(
    const ModelData& model,
    std::size_t index,
    std::size_t depth,
    SubresourceKeys& keys,
    std::vector<std::string>& out
)
{
    if (index >= model.nodes.size() || depth > model.nodes.size()) {
        return;
    }
    out[index] = keys.next(kNodeKind, model.nodes[index].name, index);
    for (const std::size_t child : model.nodes[index].children) {
        collectNodeKeys(model, child, depth + 1, keys, out);
    }
}

// Скин узла с мешем: скелет из вложенных ресурсов и кости - узлы модели по ID.
void addMeshSkin(
    Node3D& node,
    const ModelSkin& skin,
    const std::map<std::string, ResourceId>& subresources,
    const std::vector<std::string>& nodeKeys
)
{
    const auto found = subresources.find(skin.key);
    MeshSkin& added = node.addComponent<MeshSkin>();
    added.skin = {found != subresources.end() ? found->second : ResourceId{0}};
    for (const std::size_t joint : skin.joints) {
        const bool known = joint < nodeKeys.size() && !nodeKeys[joint].empty();
        added.bones.push_back(NodeRef{known ? modelNodeId(nodeKeys[joint]) : NodeId{0}});
    }
}

// Строит дерево модели и запоминает ключи узлов в порядке обхода (узел, затем
// дети по порядку) - в том же порядке их пишет ветка.
struct ModelTreeBuilder {
    const ModelData& model;
    const std::map<std::string, ResourceId>& subresources;
    ResourceCache& cache;
    // Ключи узлов по индексу в файле (collectNodeKeys).
    std::vector<std::string> nodeKeys;
    std::vector<std::string> order;

    void addNode(Node3D& parent, std::size_t index, std::size_t depth)
    {
        // Испорченный файл мог бы зациклить дерево на себя.
        if (index >= model.nodes.size() || depth > model.nodes.size()) {
            return;
        }
        const ModelNode& source = model.nodes[index];
        order.push_back(nodeKeys[index]);
        auto node = std::make_unique<Node3D>();
        node->setName(modelNodeName(source));
        node->transform().setPosition(source.position);
        node->transform().setRotation(source.rotation);
        node->transform().setScale(source.scale);
        if (source.mesh && *source.mesh < model.meshes.size()) {
            if (const auto mesh = subresources.find(model.meshes[*source.mesh]); mesh != subresources.end()) {
                addMeshRenderer(*node, mesh->second, &model, subresources, cache);
                if (source.skin && *source.skin < model.skins.size()) {
                    addMeshSkin(*node, model.skins[*source.skin], subresources, nodeKeys);
                }
            }
        }
        Node3D& added = *node;
        parent.addChild(std::move(node));
        for (const std::size_t child : source.children) {
            addNode(added, child, depth + 1);
        }
    }
};

// Выводит ID узлов ветки из ключей (в порядке обхода), ID компонентов - из ID
// узла и типа: у узла модели компонентов разного типа не больше одного.
void assignStableIds(Json& node, const std::vector<std::string>& keys, std::size_t& next)
{
    const std::uint64_t id = next < keys.size() ? modelNodeId(keys[next]) : newObjectId();
    ++next;
    node[kId] = idToJson(id);
    if (const auto components = node.find(kComponents); components != node.end()) {
        for (Json& component : *components) {
            component[kId] = idToJson(deriveId(id, stableHash(component.value(kType, ""))));
        }
    }
    if (const auto children = node.find(kChildren); children != node.end()) {
        for (Json& child : *children) {
            assignStableIds(child, keys, next);
        }
    }
}

Json branchWithIds(const TypeRegistry& registry, const Node& root, const std::vector<std::string>& keys)
{
    Json branch = SceneBranches::write(registry, root);
    std::size_t next = 0;
    assignStableIds(branch, keys, next);

    return branch;
}

} // namespace

std::optional<Json> modelBranch(
    ResourceId resource,
    ResourceCache& cache,
    const ResourceDatabase* resources,
    const TypeRegistry& registry
)
{
    static const std::map<std::string, ResourceId> kNoSubresources;
    if (const ModelData* model = cache.find<ModelData>(resource)) {
        const auto& subresources = resources ? resources->subresources(resource) : kNoSubresources;
        auto root = std::make_unique<Node3D>();
        const auto path = resources ? resources->path(resource) : std::nullopt;
        root->setName(path ? toUtf8(path->stem()) : std::string(kUnnamedModelNode));
        std::vector<std::string> nodeKeys(model->nodes.size());
        SubresourceKeys keys;
        for (const std::size_t index : model->roots) {
            collectNodeKeys(*model, index, 0, keys, nodeKeys);
        }
        ModelTreeBuilder builder{*model, subresources, cache, std::move(nodeKeys), {kRootKey}};
        for (const std::size_t index : model->roots) {
            builder.addNode(*root, index, 0);
        }
        // Анимации файла - проигрывателю корня: их дорожки называют узлы
        // путями от него. Какую играть, решает игра.
        if (!model->animations.empty()) {
            auto& player = root->addComponent<AnimationPlayer>();
            for (const std::string& key : model->animations) {
                if (const auto found = subresources.find(key); found != subresources.end()) {
                    player.animations.push_back({found->second});
                }
            }
        }

        return branchWithIds(registry, *root, builder.order);
    }
    if (!cache.find<MeshData>(resource)) {
        return std::nullopt;
    }
    const ResourceId file = resources ? resources->fileOf(resource) : 0;
    // Встроенный меш не лежит в файле модели: он без материалов.
    const ModelData* model = file != 0 && file != resource ? cache.find<ModelData>(file) : nullptr;
    const std::string_view key = resources ? resources->key(resource) : std::string_view();
    const std::string_view name = subresourceName(key);
    auto node = std::make_unique<Node3D>();
    node->setName(name.empty() ? kUnnamedMesh : std::string(name));
    addMeshRenderer(*node, resource, model, resources ? resources->subresources(file) : kNoSubresources, cache);

    return branchWithIds(registry, *node, {key.empty() ? std::string(kUnnamedMesh) : std::string(key)});
}

} // namespace yqlora
