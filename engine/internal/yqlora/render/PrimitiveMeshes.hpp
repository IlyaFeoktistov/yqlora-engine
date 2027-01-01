#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/MeshData.hpp"

#include <cstdint>

namespace yqlora {

// Простые фигуры с центром в начале координат.
YQLORA_API MeshData makeCube();   // ребро 1
YQLORA_API MeshData makeSphere(); // радиус 0.5
YQLORA_API MeshData makePlane();  // 1 x 1 на плоскости XZ, нормаль вверх
// Та же плоскость из segments x segments клеток: её вершины может двигать
// вершинный шейдер (волны воды, флаг).
YQLORA_API MeshData makePlaneGrid(std::uint32_t segments);
// Клеток по стороне у встроенной плоскости с сеткой (builtin::kPlaneGridMesh).
inline constexpr std::uint32_t kPlaneGridSegments = 64;
// Клеток на сторону встроенного меша ткани: 25 x 25 = 625 частиц.
inline constexpr std::uint32_t kClothGridSegments = 24;
// Ось Y, радиус 0.5, высота 2 (у капсулы - вместе с полусферами): как у
// коллайдеров по умолчанию, поэтому игрок из капсулы - меш и коллайдер одного размера.
YQLORA_API MeshData makeCapsule();
YQLORA_API MeshData makeCylinder();

} // namespace yqlora
