#pragma once

#include "yqlora/resource/ResourceId.hpp"

#include <string>

namespace yqlora {
class Node;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Ключ перевода подписи встроенного меша в меню "Создать > Меш" по его
// английскому имени (BuiltinMesh::name).
std::string builtinMeshLabelKey(std::string_view meshName);

// Узел с MeshRenderer встроенного меша mesh (куб, плоскость, плоскость с
// сеткой и другие) там, куда смотрит окно сцены (по правилам dropPoint),
// ребёнком корня одной правкой; узел выбирается. nullptr, если такого
// встроенного меша нет.
Node* createBuiltinMesh(EditorSession& session, ResourceId mesh, const SnapSettings& snap);

} // namespace yqlora::editor
