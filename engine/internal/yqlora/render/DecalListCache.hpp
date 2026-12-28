#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <compare>
#include <cstdint>
#include <map>
#include <vector>

namespace yqlora {

// Списки декалей подмешей между кадрами: декали кадра те же, что в прошлом
// (их коробки, слои, приоритеты и порядок), - подмеш, чьи границы и слой не
// сменились, берёт прошлый список, а не перебирает все декали снова. Так
// неподвижный уровень с неподвижными декалями считает списки один раз.
class YQLORA_API DecalListCache {
public:
    // Списки подмешей кадра frame (FrameData::decalLists,
    // DrawItem::decalOffset), как assignDecals.
    void assign(FrameData& frame);

    // Сколько раз список подмеша считался заново за всё время (тесты).
    std::uint64_t rebuilt() const
    {
        return m_rebuilt;
    }

private:
    struct Key {
        NodeId node = 0;
        std::uint32_t firstIndex = 0;

        auto operator<=>(const Key&) const = default;
    };
    struct Cached {
        Bounds bounds{};
        int layer = 0;
        std::vector<std::uint16_t> decals;
        std::uint64_t seenFrame = 0;
    };

    std::map<Key, Cached> m_items;
    std::uint64_t m_decalsKey = 0;
    std::uint64_t m_frame = 0;
    std::uint64_t m_rebuilt = 0;
};

} // namespace yqlora
