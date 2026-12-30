#include "yqlora/render/DrawBatches.hpp"

#include <unordered_map>

namespace yqlora {

namespace {

// Меньше стольких одинаковых подмешей группой не рисуются.
constexpr std::uint32_t kMinBatchItems = 2;
// Материал и замены в ключе формы: у всех одни.
constexpr std::size_t kAnyMaterial = static_cast<std::size_t>(-1);

struct BatchKey {
    ResourceId mesh = 0;
    std::uint64_t revision = 0;
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::size_t material = kAnyMaterial;
    std::size_t overrides = kAnyMaterial;
    int layer = 0;
    bool receiveShadows = true;

    bool operator==(const BatchKey&) const = default;
};

struct BatchKeyHash {
    std::size_t operator()(const BatchKey& key) const
    {
        // Смешивание boost::hash_combine.
        constexpr std::size_t kGolden = 0x9e3779b97f4a7c15ULL;
        constexpr int kShiftLeft = 6;
        constexpr int kShiftRight = 2;
        std::size_t seed = 0;
        const auto mix = [&](std::size_t value) {
            seed ^= value + kGolden + (seed << kShiftLeft) + (seed >> kShiftRight);
        };
        mix(std::hash<ResourceId>{}(key.mesh));
        mix(std::hash<std::uint64_t>{}(key.revision));
        mix(key.firstIndex);
        mix(key.indexCount);
        mix(key.material);
        mix(key.overrides);
        mix(static_cast<std::size_t>(key.layer));
        mix(key.receiveShadows ? 1U : 0U);

        return seed;
    }
};

bool batchable(const DrawItem& item, const BatchFilter& filter)
{
    return item.mesh && item.skinCount == 0 && !item.instances && item.lodFade == 0.0f && (!filter || filter(item));
}

BatchKey keyOf(const DrawItem& item, BatchBy by)
{
    BatchKey key{
        .mesh = item.meshId,
        .revision = item.meshRevision,
        .firstIndex = item.firstIndex,
        .indexCount = item.indexCount,
    };
    if (by == BatchBy::Surface) {
        key.material = item.material;
        key.overrides = item.overrides;
        key.layer = item.layer;
        key.receiveShadows = item.receiveShadows;
    }

    return key;
}

} // namespace

DrawBatches batchDraws(std::span<const DrawItem* const> items, BatchBy by, const BatchFilter& filter)
{
    constexpr std::size_t kAlone = static_cast<std::size_t>(-1);
    // Сначала группа каждого подмеша и размеры групп, потом экземпляры
    // подряд по группам.
    struct Group {
        std::size_t first = 0;
        std::uint32_t count = 0;
    };
    std::unordered_map<BatchKey, std::size_t, BatchKeyHash> groupOf;
    std::vector<Group> groups;
    std::vector<std::size_t> itemGroups(items.size(), kAlone);
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (!batchable(*items[i], filter)) {
            continue;
        }
        const auto [found, added] = groupOf.try_emplace(keyOf(*items[i], by), groups.size());
        if (added) {
            groups.push_back({.first = i});
        }
        ++groups[found->second].count;
        itemGroups[i] = found->second;
    }

    DrawBatches result;
    std::vector<std::size_t> batchOfGroup(groups.size(), kAlone);
    std::vector<std::uint32_t> filled(groups.size(), 0);
    std::uint32_t nextInstance = 0;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::size_t group = itemGroups[i];
        if (group == kAlone || groups[group].count < kMinBatchItems) {
            result.batches.push_back({.item = items[i]});
            continue;
        }
        if (groups[group].first == i) {
            batchOfGroup[group] = result.batches.size();
            result.batches.push_back(
                {.item = items[i], .firstInstance = nextInstance, .instanceCount = groups[group].count}
            );
            nextInstance += groups[group].count;
        }
    }
    result.instances.resize(nextInstance);
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::size_t group = itemGroups[i];
        if (group == kAlone || groups[group].count < kMinBatchItems) {
            continue;
        }
        const DrawBatch& batch = result.batches[batchOfGroup[group]];
        result.instances[batch.firstInstance + filled[group]++] = meshInstance(items[i]->world);
    }

    return result;
}

DrawBatches separateDraws(std::span<const DrawItem* const> items)
{
    DrawBatches result;
    result.batches.reserve(items.size());
    for (const DrawItem* item : items) {
        result.batches.push_back({.item = item});
    }

    return result;
}

} // namespace yqlora
