#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <span>
#include <string_view>

namespace yqlora {

// Текстура, встроенная в движок; ID постоянные, см. BuiltinResources.hpp.
struct BuiltinTexture {
    ResourceId id;
    std::string_view name;
    TextureData (*make)();
};

YQLORA_API std::span<const BuiltinTexture> builtinTextures();

// Текстура-сетка: одна клетка, линии через четверть, рамка по краю и метка
// в середине; цвета в sRGB. Сторона - kGridTextureSize пикселей.
YQLORA_API TextureData makeGridTexture(std::uint8_t base, std::uint8_t lines, std::uint8_t border);

inline constexpr int kGridTextureSize = 256;

// Пятна и разводы грязи на объективе на чёрном (LensDirt) и звезда лучей
// бликов (LensFlare): множители света, линейные. Одни и те же в каждой сборке.
YQLORA_API TextureData makeLensDirtTexture();
YQLORA_API TextureData makeLensStarburstTexture();

} // namespace yqlora
