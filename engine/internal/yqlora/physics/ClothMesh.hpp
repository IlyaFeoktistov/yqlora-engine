#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace yqlora {

struct MeshData;

// Меш симуляции ткани, построенный из меша отрисовки. Вершины отрисовки с
// одним и тем же положением (шов развёртки, жёсткое ребро) - одна частица,
// иначе ткань разошлась бы по шву. Порядок частиц - порядок первого
// появления их вершин, поэтому у одного меша он всегда один и тот же: по
// нему хранятся веса закрепления.
struct ClothMesh {
    // Частицы в осях узла, как в меше отрисовки.
    std::vector<Vec3> positions;
    // Треугольники основного уровня по частицам, без вырожденных.
    std::vector<std::array<std::uint32_t, 3>> triangles;
    // Частица каждой вершины отрисовки.
    std::vector<std::uint32_t> particleOf;
};

YQLORA_API ClothMesh weldClothMesh(const MeshData& mesh);

// Масса частиц: каждая берёт треть площади своих треугольников (в мире, по
// положениям world) на массу квадратного метра. Частица без треугольников
// получает массу самого лёгкого треугольника, чтобы не быть бесконечно
// лёгкой.
YQLORA_API std::vector<float> clothParticleMasses(
    const ClothMesh& cloth,
    std::span<const Vec3> world,
    float massPerSquareMeter
);

// Ставит вершины drawn (копии меша отрисовки) по частицам local в осях
// узла: положения, гладкие нормали по треугольникам частиц, касательные по
// развёртке и границы. Подмеши и уровни детализации не меняются.
YQLORA_API void poseClothVertices(const ClothMesh& cloth, std::span<const Vec3> local, MeshData& drawn);

} // namespace yqlora
