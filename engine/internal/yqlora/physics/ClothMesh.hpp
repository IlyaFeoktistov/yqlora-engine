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

// Нормали частиц по частицам local: сумма векторных произведений их
// треугольников (большой треугольник весит больше), единичные.
YQLORA_API std::vector<Vec3> clothParticleNormals(const ClothMesh& cloth, std::span<const Vec3> local);

// Ставит вершины drawn (копии меша отрисовки) по частицам local в осях
// узла: положения, гладкие нормали по треугольникам частиц, касательные по
// развёртке и границы. Подмеши и уровни детализации не меняются.
YQLORA_API void poseClothVertices(const ClothMesh& cloth, std::span<const Vec3> local, MeshData& drawn);

// Привязка меша отрисовки к мешу симуляции: каждая вершина отрисовки
// запоминает ближайший к ней треугольник симуляции, барицентрические
// координаты ближайшей точки на нём и своё смещение, нормаль и касательную
// в рамке этой точки (нормаль - по нормалям частиц, первая ось - по первому
// ребру треугольника). Рамка плавно меняется вдоль ткани, поэтому
// подробный меш не ломается по рёбрам грубого.
struct ClothBinding {
    struct Attach {
        std::uint32_t triangle = 0;
        Vec3 barycentric{1.0f, 0.0f, 0.0f};
        Vec3 offset{0.0f};
        Vec3 normal{0.0f, 1.0f, 0.0f};
        Vec3 tangent{1.0f, 0.0f, 0.0f};
    };

    std::vector<Attach> vertices;
};

// Привязка вершин render к треугольникам sim в позе покоя (оба меша - в
// осях узла). У sim без треугольников - пусто.
YQLORA_API ClothBinding bindClothMesh(const ClothMesh& sim, const MeshData& render);

// Ставит вершины drawn (копии меша отрисовки) по частицам sim в local:
// положения, нормали и касательные из рамок точек привязки, и границы.
YQLORA_API void poseBoundVertices(
    const ClothMesh& sim,
    const ClothBinding& binding,
    std::span<const Vec3> local,
    MeshData& drawn
);

} // namespace yqlora
