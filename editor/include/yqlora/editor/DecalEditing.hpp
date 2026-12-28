#pragma once

#include "yqlora/editor/Snapping.hpp"
#include "yqlora/scene/Node3D.hpp"

#include <memory>

namespace yqlora::editor {

class EditorSession;

// Узел "Decal" с декалью материала по умолчанию (Default Decal): новая
// декаль сразу видна.
std::unique_ptr<Node3D> makeDecalNode();

// Декаль в сцене одной правкой, ребёнком корня: на поверхности, куда
// смотрит окно сцены, проецирует в неё (своя -Z против нормали); мимо
// поверхностей - на землю (dropPoint), проецирует вниз.
Node3D* createDecal(EditorSession& session, const SnapSettings& snap);

} // namespace yqlora::editor
