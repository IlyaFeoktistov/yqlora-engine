#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/MeshData.hpp"

namespace yqlora {

class BlockoutShape;

// Меш фигуры блокаута по её виду и размерам, в осях узла: замкнутый
// (кроме лестницы без боков), нормали наружу, плоские грани, UV в метрах
// по плоскости каждой грани, один подмеш.
YQLORA_API MeshData buildBlockoutMesh(const BlockoutShape& shape);

} // namespace yqlora
