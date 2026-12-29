#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv0{0.0f};
    // Как TANGENT в glTF: xyz - направление роста u, w - знак бинормали
    // (cross(normal, tangent.xyz) * w смотрит вверх по картинке), поэтому
    // работают и зеркальные развёртки.
    Vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};
};

// Кости вершины меша со скином: до четырёх костей скелета (номера в списке
// костей SkinData и MeshSkin::bones) с весами, в сумме 1. Номера хранятся
// числами с плавающей точкой: так их читает любой профиль шейдеров, а
// точны они до 2^24, с запасом больше любого скелета.
struct VertexSkin {
    Vec4 joints{0.0f};
    Vec4 weights{1.0f, 0.0f, 0.0f, 0.0f};

    bool operator==(const VertexSkin&) const = default;
};

// Часть меша со своим материалом. Индекс подмеша в MeshData::submeshes -
// слот материала у MeshRenderer, поэтому порядок подмешей постоянный.
struct SubMesh {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    // Материал исходного файла (индекс материала в glTF); nullopt - без
    // материала. По нему импорт материалов найдёт, что куда положить.
    std::optional<int> sourceMaterial{};
    // Его имя в файле: так называется слот в инспекторе. Пусто - без имени.
    std::string sourceMaterialName{};
};

struct Bounds {
    Vec3 min{0.0f};
    Vec3 max{0.0f};
};

// Диапазон индексов одного подмеша.
struct IndexRange {
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;

    bool operator==(const IndexRange&) const = default;
};

// Упрощённый уровень детализации меша: свои треугольники на вершинах меша.
// Подмеши - по слотам основного уровня (MeshData::submeshes), firstIndex -
// в indices этого уровня; подмеш, от которого ничего не осталось, пустой.
struct MeshLod {
    std::vector<std::uint32_t> indices;
    std::vector<IndexRange> submeshes;
    // Уровень рисуется, когда меш занимает на экране по высоте меньше этой
    // доли (диаметр сферы вокруг границ к высоте кадра).
    float screenSize = 0.0f;
};

// Геометрия на стороне CPU, откуда бы она ни пришла: встроенная фигура,
// файл модели, код игры. Треугольники перечислены против часовой стрелки,
// если смотреть снаружи: задние грани отсекаются.
struct MeshData {
    static constexpr std::string_view kResourceKind = kinds::kMesh;
    // Индексов на треугольник.
    static constexpr std::size_t kTriangleCorners = 3;

    std::vector<Vertex> vertices;
    // Кости вершин по порядку vertices у меша со скином; пусто у
    // неподвижного - отдельным потоком, чтобы неподвижные меши за него не
    // платили ни памятью, ни шириной вершины.
    std::vector<VertexSkin> skin;
    std::vector<std::uint32_t> indices;
    // Покрывают все индексы по порядку; хотя бы один, если индексы есть.
    std::vector<SubMesh> submeshes;
    Bounds bounds;
    // Уровни детализации после основного, от подробного к грубому, с
    // убывающим screenSize. Основной уровень - indices и submeshes: его
    // берут физика, навигация и всё, кроме рисования.
    std::vector<MeshLod> lods;
};

// Уровней у меша вместе с основным.
inline std::size_t meshLevels(const MeshData& mesh)
{
    return mesh.lods.size() + 1;
}

// Индексы всех уровней подряд, от основного: так их получает видеокарта.
YQLORA_API std::vector<std::uint32_t> drawnIndices(const MeshData& mesh);

// Подмеш slot уровня level в индексах drawnIndices; пустой, если уровня
// или слота нет.
YQLORA_API IndexRange levelRange(const MeshData& mesh, std::size_t level, std::size_t slot);

// Границы по вершинам; у меша без вершин - нулевые.
YQLORA_API Bounds computeBounds(const std::vector<Vertex>& vertices);

// Один подмеш на все индексы и границы: так заканчивают меш с одним материалом.
YQLORA_API void finishSingleMaterial(MeshData& mesh);

} // namespace yqlora
