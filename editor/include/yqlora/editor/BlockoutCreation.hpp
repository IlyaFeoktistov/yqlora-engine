#pragma once

#include "yqlora/blockout/BlockoutShape.hpp"

namespace yqlora {
class Node;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Новая фигура блокаута вида kind там, куда смотрит окно сцены
// (EditorSession::viewRay, по правилам dropPoint): узел makeBlockoutNode с
// материалом блокаута сессии (EditorSession::blockoutMaterial),
// одним шагом отмены; узел выбирается. Фигура - 1 м, стена - 4 x 3 x 0.2 м.
Node* createBlockoutShape(EditorSession& session, BlockoutKind kind, const SnapSettings& snap);

} // namespace yqlora::editor
