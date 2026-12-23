#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/math/Math.hpp"
#include "yqlora/math/Rect.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <optional>

namespace yqlora {

class Node;
class UiDrawList;

// Что интерфейсу нужно знать о текстуре, чтобы её положить: размер в
// пикселях и границы разреза (левая, верхняя, правая, нижняя).
struct UiTextureInfo {
    Vec2 size{0.0f};
    Vec4 borders{0.0f};
};

// Текстура id из ресурсов сцены узла node; nullopt, если узел вне сцены или
// текстура не загрузилась.
YQLORA_API std::optional<UiTextureInfo> uiTextureInfo(const Node& node, ResourceId id);

// Кладёт текстуру id в rect: из девяти частей, если sliced и у неё есть
// границы, иначе целиком. Незагруженная текстура рисуется белой.
YQLORA_API void addTexture(
    UiDrawList& list,
    const Node& node,
    const Rect& rect,
    const Vec4& color,
    ResourceId id,
    bool sliced
);

} // namespace yqlora
