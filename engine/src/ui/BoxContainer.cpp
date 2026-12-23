#include "yqlora/ui/BoxContainer.hpp"

#include "yqlora/ui/RowLayout.hpp"

#include <algorithm>
#include <cstddef>
#include <numeric>

namespace yqlora {

namespace {

constexpr float kHalf = 0.5f;

} // namespace

BoxContainer::BoxContainer(std::string name, bool vertical)
    : Container(std::move(name))
    , m_vertical(vertical)
{
}

void BoxContainer::setSeparation(float separation)
{
    m_separation = std::max(separation, 0.0f);
    invalidateLayout();
}

void BoxContainer::setAlignment(BoxAlignment alignment)
{
    m_alignment = alignment;
    invalidateLayout();
}

Vec2 BoxContainer::contentMinimumSize() const
{
    const int along = m_vertical ? 1 : 0;
    const int across = 1 - along;
    Vec2 size(0.0f);
    int count = 0;
    forEachChildControl([&](Control& child) {
        size[along] += child.minimumSize()[along];
        size[across] = std::max(size[across], child.minimumSize()[across]);
        ++count;
    });
    if (count > 1) {
        size[along] += m_separation * static_cast<float>(count - 1);
    }

    return size;
}

void BoxContainer::layoutChildren()
{
    const std::vector<Control*> children = controlsUnder(*this);
    if (children.empty()) {
        return;
    }
    const int along = m_vertical ? 1 : 0;
    std::vector<RowPart> parts;
    for (const Control* child : children) {
        const RectTransform& rt = child->rectTransform();
        parts.push_back({
            .minimum = child->minimumSize()[along],
            .expand = m_vertical ? rt.verticalExpand() : rt.horizontalExpand(),
            .ratio = rt.stretchRatio(),
        });
    }

    const float separations = m_separation * static_cast<float>(children.size() - 1);
    const float available = rect().size[along] - separations;
    const std::vector<float> sizes = distributeRow(parts, available);

    // Свободное место остаётся, только если никто не растягивается.
    const float leftover = std::max(available - std::accumulate(sizes.begin(), sizes.end(), 0.0f), 0.0f);
    float cursor = rect().position[along];
    if (m_alignment == BoxAlignment::Center) {
        cursor += leftover * kHalf;
    } else if (m_alignment == BoxAlignment::End) {
        cursor += leftover;
    }
    for (std::size_t i = 0; i < children.size(); ++i) {
        Rect slot = rect();
        slot.position[along] = cursor;
        slot.size[along] = sizes[i];
        arrange(*children[i], fittedRect(*children[i], slot));
        cursor += sizes[i] + m_separation;
    }
}

} // namespace yqlora
