#include "yqlora/ui/UiTextures.hpp"

#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"
#include "yqlora/ui/UiDrawList.hpp"

namespace yqlora {

std::optional<UiTextureInfo> uiTextureInfo(const Node& node, ResourceId id)
{
    if (id == 0 || !node.scene()) {
        return std::nullopt;
    }
    const LoadedData<TextureData> texture = node.scene()->services().resources().get<TextureData>(id);
    if (!texture) {
        return std::nullopt;
    }
    const SliceBorders& slice = texture.data->slice;

    return UiTextureInfo{
        .size = Vec2(static_cast<float>(texture.data->width), static_cast<float>(texture.data->height)),
        .borders = Vec4(slice.left, slice.top, slice.right, slice.bottom),
    };
}

void addTexture(UiDrawList& list, const Node& node, const Rect& rect, const Vec4& color, ResourceId id, bool sliced)
{
    const std::optional<UiTextureInfo> info = uiTextureInfo(node, id);
    if (!info) {
        list.addRect(rect, color);

        return;
    }
    if (sliced && info->borders != Vec4(0.0f)) {
        list.addNineSlice(rect, color, id, info->size, info->borders);
    } else {
        list.addRect(rect, color, id);
    }
}

} // namespace yqlora
