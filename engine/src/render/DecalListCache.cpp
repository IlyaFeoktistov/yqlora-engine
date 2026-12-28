#include "yqlora/render/DecalListCache.hpp"

#include "yqlora/core/StableHash.hpp"
#include "yqlora/render/FrameExtract.hpp"

#include <algorithm>
#include <bit>

namespace yqlora {

namespace {

bool touches(const Bounds& a, const Bounds& b)
{
    return glm::all(glm::lessThanEqual(a.min, b.max)) && glm::all(glm::lessThanEqual(b.min, a.max));
}

float volumeOf(const Bounds& bounds)
{
    const Vec3 size = bounds.max - bounds.min;

    return size.x * size.y * size.z;
}

bool sameBounds(const Bounds& a, const Bounds& b)
{
    return a.min == b.min && a.max == b.max;
}

// Порядок наложения декалей кадра: меньший приоритет раньше, поверх него -
// больший; при равном большая коробка раньше, мелкая (след пули на пятне)
// поверх.
std::vector<std::uint16_t> blendOrder(const FrameData& frame)
{
    std::vector<std::uint16_t> order(frame.decals.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = static_cast<std::uint16_t>(i);
    }
    std::ranges::stable_sort(order, [&](std::uint16_t a, std::uint16_t b) {
        const DecalData& first = frame.decals[a];
        const DecalData& second = frame.decals[b];
        if (first.priority != second.priority) {
            return first.priority < second.priority;
        }

        return volumeOf(first.bounds) > volumeOf(second.bounds);
    });

    return order;
}

// Декали подмеша item в порядке наложения, не больше kMaxDecalsPerItem:
// лишние - первые, наименее важные.
void decalsOf(
    const FrameData& frame,
    const DrawItem& item,
    std::span<const std::uint16_t> order,
    std::vector<std::uint16_t>& result
)
{
    result.clear();
    for (const std::uint16_t index : order) {
        const DecalData& decal = frame.decals[index];
        if (inMask(decal.layers, item.layer) && touches(decal.bounds, item.bounds)) {
            result.push_back(index);
        }
    }
    if (result.size() > kMaxDecalsPerItem) {
        result.erase(result.begin(), result.end() - static_cast<std::ptrdiff_t>(kMaxDecalsPerItem));
    }
}

void place(FrameData& frame, DrawItem& item, std::span<const std::uint16_t> decals)
{
    item.decalOffset = static_cast<std::uint32_t>(frame.decalLists.size());
    item.decalCount = static_cast<std::uint32_t>(decals.size());
    frame.decalLists.insert(frame.decalLists.end(), decals.begin(), decals.end());
}

std::uint64_t floatBits(float value)
{
    return std::bit_cast<std::uint32_t>(value);
}

// Ключ того, что решает, куда ложатся декали: их коробки, слои, приоритеты
// и порядок.
std::uint64_t decalsKey(const FrameData& frame)
{
    std::uint64_t key = frame.decals.size();
    for (const DecalData& decal : frame.decals) {
        for (int axis = 0; axis < 3; ++axis) {
            key = mixHash(key, floatBits(decal.bounds.min[axis]));
            key = mixHash(key, floatBits(decal.bounds.max[axis]));
        }
        key = mixHash(key, decal.layers);
        key = mixHash(key, static_cast<std::uint64_t>(static_cast<std::int64_t>(decal.priority)));
    }

    return key;
}

} // namespace

void assignDecals(FrameData& frame)
{
    frame.decalLists.clear();
    if (frame.decals.empty()) {
        return;
    }
    const std::vector<std::uint16_t> order = blendOrder(frame);
    std::vector<std::uint16_t> found;
    for (DrawItem& item : frame.drawItems) {
        decalsOf(frame, item, order, found);
        place(frame, item, found);
    }
}

void DecalListCache::assign(FrameData& frame)
{
    ++m_frame;
    frame.decalLists.clear();
    const std::uint64_t key = decalsKey(frame);
    if (key != m_decalsKey) {
        m_decalsKey = key;
        m_items.clear();
    }
    if (frame.decals.empty()) {
        return;
    }
    const std::vector<std::uint16_t> order = blendOrder(frame);
    for (DrawItem& item : frame.drawItems) {
        Cached& cached = m_items[{item.node, item.firstIndex}];
        if (cached.seenFrame == 0 || cached.layer != item.layer || !sameBounds(cached.bounds, item.bounds)) {
            cached.bounds = item.bounds;
            cached.layer = item.layer;
            decalsOf(frame, item, order, cached.decals);
            ++m_rebuilt;
        }
        cached.seenFrame = m_frame;
        place(frame, item, cached.decals);
    }
    // Подмеши, которых в кадре нет, забываются.
    std::erase_if(m_items, [&](const auto& entry) {
        return entry.second.seenFrame != m_frame;
    });
}

} // namespace yqlora
