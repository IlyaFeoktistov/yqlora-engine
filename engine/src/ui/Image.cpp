#include "yqlora/ui/Image.hpp"

#include "yqlora/ui/UiDrawList.hpp"
#include "yqlora/ui/UiTextures.hpp"

#include <algorithm>

namespace yqlora {

void Image::draw(UiDrawList& list) const
{
    if (m_mode != ImageMode::KeepAspect) {
        addTexture(list, *this, rect(), m_color, m_texture.id, m_mode == ImageMode::NineSlice);

        return;
    }
    const std::optional<UiTextureInfo> info = uiTextureInfo(*this, m_texture.id);
    if (!info || info->size.x <= 0.0f || info->size.y <= 0.0f) {
        addTexture(list, *this, rect(), m_color, m_texture.id, false);

        return;
    }
    const float scale = std::min(rect().size.x / info->size.x, rect().size.y / info->size.y);
    const Vec2 size = info->size * scale;
    list.addRect({rect().center() - size * math::kHalf, size}, m_color, m_texture.id);
}

} // namespace yqlora
