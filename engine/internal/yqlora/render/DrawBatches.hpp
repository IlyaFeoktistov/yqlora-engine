#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace yqlora {

// Вызов отрисовки прохода: один подмеш или группа одинаковых подмешей
// одним вызовом с экземплярами.
struct DrawBatch {
    // Первый подмеш группы: меш, диапазон индексов, материал и замены у
    // всей группы его.
    const DrawItem* item = nullptr;
    // Экземпляры группы - DrawBatches::instances с firstInstance; 0 - item
    // рисуется сам, своим world.
    std::uint32_t firstInstance = 0;
    std::uint32_t instanceCount = 0;
};

struct DrawBatches {
    std::vector<DrawBatch> batches{};
    // Мировые матрицы подмешей групп подряд, группа за группой.
    std::vector<MeshInstance> instances{};
};

// Что у подмешей группы должно совпадать, кроме меша и диапазона индексов.
enum class BatchBy : std::uint8_t {
    // Материал, замены, receiveShadows и слой: проход красит подмеши
    // материалом.
    Surface,
    // Ничего: проход рисует только форму одним конвейером (тени без
    // альфа-теста).
    Shape,
};

// Подмеш, который проход может нарисовать в группе (например, неподвижный,
// когда проход пишет векторы движения); пустая - любой.
using BatchFilter = std::function<bool(const DrawItem&)>;

// Вызовы прохода по подмешам items: одинаковые (тот же меш той же ревизии,
// тот же диапазон индексов, совпадает то, что требует by) - одной группой,
// если их хотя бы два. В группу не идут подмеши со скином, со своими
// экземплярами и в полосе растворения уровня детализации. Вызовы - в
// порядке первого подмеша каждого, экземпляры группы - в порядке items.
YQLORA_API DrawBatches batchDraws(std::span<const DrawItem* const> items, BatchBy by, const BatchFilter& filter = {});

// Каждый подмеш items своим вызовом, по порядку (прозрачное: порядок
// смешивания важнее числа вызовов).
YQLORA_API DrawBatches separateDraws(std::span<const DrawItem* const> items);

} // namespace yqlora
