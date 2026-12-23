#include "yqlora/ui/Center.hpp"

namespace yqlora {

Vec2 Center::contentMinimumSize() const
{
    Vec2 size(0.0f);
    forEachChildControl([&](Control& child) {
        size = glm::max(size, child.minimumSize());
    });

    return size;
}

void Center::layoutChildren()
{
    forEachChildControl([&](Control& child) {
        const Vec2 size = child.minimumSize();
        arrange(child, {rect().center() - size * math::kHalf, size});
    });
}

} // namespace yqlora
