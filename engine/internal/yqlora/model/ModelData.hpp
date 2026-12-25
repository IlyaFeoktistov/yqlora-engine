#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Имя узла модели без имени в файле: так он называется в префабе модели и
// в путях дорожек её анимаций.
inline constexpr std::string_view kUnnamedModelNode = "Node3D";

// Узел модели из файла с локальным трансформом относительно родителя.
struct ModelNode {
    std::string name;
    Vec3 position{0.0f};
    Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f};
    // Индекс в ModelData::meshes; nullopt - узел без меша.
    std::optional<std::size_t> mesh;
    // Индекс в ModelData::skins у узла с мешем со скином; nullopt - без скина.
    std::optional<std::size_t> skin;
    // Индексы в ModelData::nodes.
    std::vector<std::size_t> children;
};

// Скин файла модели: ключ вложенного SkinData и кости - узлы модели
// (индексы в ModelData::nodes) в порядке костей скина.
struct ModelSkin {
    std::string key;
    std::vector<std::size_t> joints;
};

// Дерево узлов модели, ресурс самого файла модели: по нему модель ставится в
// сцену. Меши и материалы - вложенные ресурсы файла; здесь только их ключи,
// ID даёт .meta (ResourceDatabase::subresources). Один меш у нескольких узлов -
// один ключ.
struct ModelData {
    static constexpr std::string_view kResourceKind = kinds::kModel;

    std::vector<ModelNode> nodes;
    // Узлы верхнего уровня, индексы в nodes.
    std::vector<std::size_t> roots;
    // Ключи вложенных мешей по индексу меша в файле.
    std::vector<std::string> meshes;
    // Ключи вложенных материалов по индексу материала в файле: подмеш находит
    // свой через SubMesh::sourceMaterial.
    std::vector<std::string> materials;
    std::vector<ModelSkin> skins;
    // Ключи вложенных анимаций (AnimationData) по индексу анимации в файле:
    // префаб модели ставит их проигрывателю своего корня.
    std::vector<std::string> animations;
};

// Имя узла node в префабе модели.
inline std::string modelNodeName(const ModelNode& node)
{
    return node.name.empty() ? std::string(kUnnamedModelNode) : node.name;
}

} // namespace yqlora
