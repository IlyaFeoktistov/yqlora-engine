#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"

#include <cstdint>
#include <vector>

namespace yqlora {

// Сетка декалей в мире: пространство режется на кубы kDecalCellSize
// метров, куб хэшируется в одну из kDecalGridBuckets корзин, а в корзине -
// номера декалей, чьи коробки задевают хоть один её куб, по возрастанию
// (это и порядок наложения). Пиксель (decals.glsl) берёт корзину своего куба и перебирает
// только её, поэтому цена пикселя - декали рядом с ним, а не все декали
// кадра. Сетка не зависит от камеры: одна на все виды кадра (камеры, пробы
// GI, отражения). Декаль, которая задевает больше kMaxDecalGridCells кубов,
// идёт в общую корзину номер kDecalGridBuckets, её смотрит каждый пиксель.
//
// Раскладка DecalGridData::cells: по паре (начало, число) на каждую корзину
// и на общую, затем номера; начало - место в cells. Шейдер читает cells
// из текстуры шириной kDecalGridWidth.
inline constexpr float kDecalCellSize = 2.0f;
inline constexpr std::uint32_t kDecalGridBuckets = 16384;
inline constexpr std::uint64_t kMaxDecalGridCells = 512;
inline constexpr int kDecalGridWidth = 1024;
// Слов в начале cells: пары (начало, число) всех корзин и общей.
inline constexpr std::size_t kDecalGridHeader = (std::size_t{kDecalGridBuckets} + 1) * 2;
// Номеров во всех корзинах: больше - декали, что не влезли, не видны.
inline constexpr std::size_t kMaxDecalGridEntries = std::size_t{1} << 22;

// Корзина куба cell (повторяет decalBucket в decals.glsl).
YQLORA_API std::uint32_t decalBucket(const IVec3& cell);

// Куб сетки, в котором лежит точка мира.
YQLORA_API IVec3 decalCell(const Vec3& position);

// Номера декалей, которые проверяет точка мира position, по порядку
// наложения: её куба и общей корзины (как decals.glsl).
YQLORA_API std::vector<std::uint32_t> decalsAt(const DecalGridData& grid, const Vec3& position);

// Ставит frame.decals в порядок наложения (меньший приоритет раньше, при
// равном - большая коробка раньше) и пишет их сетку в frame.decalGrid: номер
// декали - её место в этом порядке, поэтому корзины шейдер сливает по
// номерам.
YQLORA_API void buildDecalGrid(FrameData& frame);

// Сетка между кадрами: пока коробки декалей и их приоритеты те же, что в
// прошлом кадре, берётся прошлая, а не строится снова. Так неподвижные
// декали раскладываются по ячейкам один раз.
class YQLORA_API DecalGridCache {
public:
    // Сетка кадра frame (FrameData::decalGrid), как buildDecalGrid.
    void assign(FrameData& frame);

    // Сколько раз сетка строилась заново за всё время (тесты).
    std::uint64_t rebuilt() const
    {
        return m_rebuilt;
    }

private:
    DecalGridData m_grid;
    std::uint64_t m_rebuilt = 0;
};

} // namespace yqlora
