#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <memory>
#include <string>

namespace yqlora::editor {

class EditorSession;

// Верёвка (Rope) между точками мира start и end.
struct RopeSettings {
    std::string name = "Rope";
    Vec3 start{0.0f, 3.0f, 0.0f};
    Vec3 end{2.0f, 3.0f, 0.0f};
    // Насколько верёвка длиннее расстояния между точками: доля, 0 - натянута.
    float slack = 0.1f;
    float radius = 0.015f;
    // Длина отрезка: по ней считается число отрезков, м.
    float segmentLength = 0.1f;
    bool attachStart = true;
    bool attachEnd = true;
};

// Узлы, за которыми следуют концы; 0 - узел верёвки.
struct RopeAnchors {
    NodeId start = 0;
    NodeId end = 0;
};

// Узел верёвки в точке start, глядящий на end, с MeshRenderer и Rope:
// длина - расстояние с запасом slack, закреплённый конец - в end. nullptr,
// если start и end совпадают.
std::unique_ptr<Node> buildRope(const RopeSettings& settings, const RopeAnchors& anchors);

// Ставит верёвку в сцену сессии одним шагом истории; концы, которые надо
// закрепить, следуют за телами под своими точками (или за узлом верёвки).
Node* createRope(EditorSession& session, const RopeSettings& settings);

} // namespace yqlora::editor
