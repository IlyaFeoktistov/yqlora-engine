#include "yqlora/render/DecalGrid.hpp"

#include "yqlora/core/StableHash.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <span>
#include <vector>

namespace yqlora {

namespace {

// Множители хэша кубов (Teschner и др., 2003); повторяют decals.glsl.
constexpr std::uint32_t kHashX = 73856093U;
constexpr std::uint32_t kHashY = 19349663U;
constexpr std::uint32_t kHashZ = 83492791U;
// Корзин вместе с общей и слов на корзину (начало, число).
constexpr std::uint32_t kAllBuckets = kDecalGridBuckets + 1;
constexpr std::size_t kHeaderWords = 2;
static_assert(kDecalGridHeader == kAllBuckets * kHeaderWords);
// Дальше этого номера кубов не считаются: коробка такой ширины - в общей
// корзине, а целые не переполняются.
constexpr float kMaxCellCoordinate = 1 << 30;

float volumeOf(const Bounds& bounds)
{
    const Vec3 size = bounds.max - bounds.min;

    return size.x * size.y * size.z;
}

// Ставит декали кадра в порядок наложения: меньший приоритет раньше,
// поверх него - больший; при равном большая коробка раньше, мелкая (след
// пули на пятне) поверх.
void sortByBlendOrder(FrameData& frame)
{
    std::ranges::stable_sort(frame.decals, [](const DecalData& first, const DecalData& second) {
        if (first.priority != second.priority) {
            return first.priority < second.priority;
        }

        return volumeOf(first.bounds) > volumeOf(second.bounds);
    });
}

IVec3 cellOf(const Vec3& position)
{
    const Vec3 cell = glm::clamp(glm::floor(position / kDecalCellSize), -kMaxCellCoordinate, kMaxCellCoordinate);

    return IVec3(cell);
}

// Кубы, которые задевает коробка: от first до last включительно; пусто -
// кубов больше kMaxDecalGridCells (или коробка не число).
struct CellRange {
    IVec3 first{0};
    IVec3 last{-1};

    bool empty() const
    {
        return glm::any(glm::lessThan(last, first));
    }
};

CellRange cellsOf(const Bounds& bounds)
{
    if (!glm::all(glm::lessThanEqual(bounds.min, bounds.max))) {
        return {};
    }
    const CellRange range{cellOf(bounds.min), cellOf(bounds.max)};
    const glm::i64vec3 sides = glm::i64vec3(range.last) - glm::i64vec3(range.first) + glm::i64vec3(1);
    const auto count = static_cast<std::uint64_t>(sides.x * sides.y * sides.z);

    return count <= kMaxDecalGridCells ? range : CellRange{};
}

// Обходит корзины декали: f(bucket) для каждого её куба (корзина может
// повториться) или для общей, если кубов слишком много.
template <typename F>
void forEachBucket(const DecalData& decal, F&& f)
{
    const CellRange range = cellsOf(decal.bounds);
    if (range.empty()) {
        f(kDecalGridBuckets);
        return;
    }
    for (int z = range.first.z; z <= range.last.z; ++z) {
        for (int y = range.first.y; y <= range.last.y; ++y) {
            for (int x = range.first.x; x <= range.last.x; ++x) {
                f(decalBucket(IVec3(x, y, z)));
            }
        }
    }
}

std::uint64_t floatBits(float value)
{
    return std::bit_cast<std::uint32_t>(value);
}

// Ключ того, что решает раскладку: коробки декалей, их приоритеты и порядок.
std::uint64_t gridKey(const FrameData& frame)
{
    std::uint64_t key = frame.decals.size();
    for (const DecalData& decal : frame.decals) {
        for (int axis = 0; axis < 3; ++axis) {
            key = mixHash(key, floatBits(decal.bounds.min[axis]));
            key = mixHash(key, floatBits(decal.bounds.max[axis]));
        }
        key = mixHash(key, static_cast<std::uint64_t>(static_cast<std::int64_t>(decal.priority)));
    }

    return key;
}

void build(const FrameData& frame, DecalGridData& grid)
{
    grid.cells.assign(kDecalGridHeader, 0U);
    if (frame.decals.empty()) {
        return;
    }
    // Последняя декаль, записанная в корзину: декаль, у которой несколько
    // кубов в одной корзине, пишется в неё один раз.
    constexpr std::uint32_t kNone = ~0U;
    std::vector<std::uint32_t> last(kAllBuckets, kNone);
    std::vector<std::uint32_t> mine;
    const auto bucketsOf = [&](std::uint32_t index) {
        mine.clear();
        forEachBucket(frame.decals[index], [&](std::uint32_t bucket) {
            if (last[bucket] != index) {
                last[bucket] = index;
                mine.push_back(bucket);
            }
        });
    };

    // Сколько номеров в каждой корзине; декаль, что не влезает в предел
    // номеров, не идёт никуда.
    std::vector<std::uint32_t> counts(kAllBuckets, 0U);
    std::vector<bool> placed(frame.decals.size(), false);
    std::size_t total = 0;
    const auto decalCount = static_cast<std::uint32_t>(frame.decals.size());
    for (std::uint32_t index = 0; index < decalCount; ++index) {
        bucketsOf(index);
        if (total + mine.size() > kMaxDecalGridEntries) {
            continue;
        }
        total += mine.size();
        placed[index] = true;
        for (const std::uint32_t bucket : mine) {
            ++counts[bucket];
        }
    }

    auto start = static_cast<std::uint32_t>(grid.cells.size());
    std::vector<std::uint32_t> next(kAllBuckets);
    for (std::uint32_t bucket = 0; bucket < kAllBuckets; ++bucket) {
        grid.cells[bucket * kHeaderWords] = start;
        grid.cells[bucket * kHeaderWords + 1] = counts[bucket];
        next[bucket] = start;
        start += counts[bucket];
    }
    grid.cells.resize(start);
    std::ranges::fill(last, kNone);
    for (std::uint32_t index = 0; index < decalCount; ++index) {
        if (!placed[index]) {
            continue;
        }
        bucketsOf(index);
        for (const std::uint32_t bucket : mine) {
            grid.cells[next[bucket]++] = index;
        }
    }
}

} // namespace

std::uint32_t decalBucket(const IVec3& cell)
{
    const glm::uvec3 bits(cell);

    return ((bits.x * kHashX) ^ (bits.y * kHashY) ^ (bits.z * kHashZ)) % kDecalGridBuckets;
}

IVec3 decalCell(const Vec3& position)
{
    return cellOf(position);
}

std::vector<std::uint32_t> decalsAt(const DecalGridData& grid, const Vec3& position)
{
    if (grid.cells.size() < kDecalGridHeader) {
        return {};
    }
    const auto bucketSpan = [&](std::uint32_t bucket) {
        const std::uint32_t start = grid.cells[bucket * kHeaderWords];
        const std::uint32_t count = grid.cells[bucket * kHeaderWords + 1];

        return std::span(grid.cells).subspan(start, count);
    };
    const std::span<const std::uint32_t> cell = bucketSpan(decalBucket(cellOf(position)));
    const std::span<const std::uint32_t> wide = bucketSpan(kDecalGridBuckets);
    std::vector<std::uint32_t> result;
    std::ranges::merge(cell, wide, std::back_inserter(result));

    return result;
}

void buildDecalGrid(FrameData& frame)
{
    sortByBlendOrder(frame);
    build(frame, frame.decalGrid);
    frame.decalGrid.key = gridKey(frame);
}

void DecalGridCache::assign(FrameData& frame)
{
    sortByBlendOrder(frame);
    const std::uint64_t key = gridKey(frame);
    if (m_rebuilt == 0 || key != m_grid.key) {
        build(frame, m_grid);
        m_grid.key = key;
        ++m_rebuilt;
    }
    frame.decalGrid = m_grid;
}

} // namespace yqlora
