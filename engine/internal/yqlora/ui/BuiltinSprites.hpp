#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/TextureData.hpp"

namespace yqlora {

// Заготовки интерфейса игрока (builtin::kUi*Texture), нарисованные кодом:
// белый цвет, форма - в альфе со сглаженным краем, поэтому их окрашивает
// цвет элемента и они не зависят от фона.
YQLORA_API TextureData makeRoundedSprite();
YQLORA_API TextureData makeFieldSprite();
YQLORA_API TextureData makeCheckmarkSprite();
YQLORA_API TextureData makeKnobSprite();
YQLORA_API TextureData makeArrowSprite();
YQLORA_API TextureData makeSoftCircleSprite();
// Логотип движка для его заставки (builtin::kEngineLogoTexture).
YQLORA_API TextureData makeEngineLogoSprite();

} // namespace yqlora
