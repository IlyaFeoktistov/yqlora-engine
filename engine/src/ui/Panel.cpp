#include "yqlora/ui/Panel.hpp"

#include "yqlora/ui/UiTextures.hpp"

namespace yqlora {

void Panel::draw(UiDrawList& list) const
{
    addTexture(list, *this, rect(), m_color, m_texture.id, true);
}

} // namespace yqlora
