#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/import/TextureImport.hpp"
#include "yqlora/render/TextureData.hpp"

namespace yqlora {

// Готовит прочитанную картинку (один мип, RGBA8 или HDR) для игры: строит
// цепочку мипов, если sampling.mipmaps, и сжимает по назначению usage, если
// compress. Цвет в sRGB фильтруется в линейном свете и с весом альфы, чтобы
// прозрачные пиксели не темнили края; нормали усредняются и нормируются.
// Карта нормалей и маска - всегда Linear. HDR остаётся половинными float:
// сжатия для HDR (BC6H) в движке нет, а BC7 его яркость обрезал бы.
YQLORA_IMPORT_API void prepareTexture(TextureData& texture, TextureUsage usage, bool compress);

} // namespace yqlora
