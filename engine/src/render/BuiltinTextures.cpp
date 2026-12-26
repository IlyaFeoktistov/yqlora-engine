#include "yqlora/render/BuiltinTextures.hpp"

#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/ui/BuiltinSprites.hpp"

#include <algorithm>
#include <cstdlib>

namespace yqlora {

namespace {

constexpr int kChannels = 4;
constexpr std::uint8_t kOpaque = 255;
// Тонкие линии через четверть клетки, рамка по краю толще.
constexpr int kSubdivisions = 4;
constexpr int kLineWidth = 1;
constexpr int kBorderWidth = 3;
// Метка в середине: крестик с плечом в эту долю клетки.
constexpr int kMarkArm = kGridTextureSize / 32;

// Цвета сеток: основа, тонкие линии, рамка (sRGB, серый).
constexpr std::uint8_t kLightBase = 160;
constexpr std::uint8_t kLightLines = 120;
constexpr std::uint8_t kLightBorder = 80;
constexpr std::uint8_t kDarkBase = 56;
constexpr std::uint8_t kDarkLines = 80;
constexpr std::uint8_t kDarkBorder = 120;

TextureData lightGrid()
{
    return makeGridTexture(kLightBase, kLightLines, kLightBorder);
}

TextureData darkGrid()
{
    return makeGridTexture(kDarkBase, kDarkLines, kDarkBorder);
}

// Расстояние до ближайшей линии с шагом step по одной оси, с переносом
// через край: рамка соседних клеток сходится в одну.
int distanceToLine(int coordinate, int step)
{
    const int offset = coordinate % step;

    return std::min(offset, step - 1 - offset);
}

} // namespace

TextureData makeGridTexture(std::uint8_t base, std::uint8_t lines, std::uint8_t border)
{
    TextureData texture;
    texture.width = kGridTextureSize;
    texture.height = kGridTextureSize;
    texture.pixels.resize(static_cast<std::size_t>(kGridTextureSize * kGridTextureSize * kChannels));
    const int step = kGridTextureSize / kSubdivisions;
    const int middle = kGridTextureSize / 2;
    for (int y = 0; y < kGridTextureSize; ++y) {
        for (int x = 0; x < kGridTextureSize; ++x) {
            std::uint8_t value = base;
            if (distanceToLine(x, step) < kLineWidth || distanceToLine(y, step) < kLineWidth) {
                value = lines;
            }
            const bool cross = (std::abs(x - middle) <= kMarkArm && std::abs(y - middle) < kBorderWidth)
                               || (std::abs(y - middle) <= kMarkArm && std::abs(x - middle) < kBorderWidth);
            if (cross || distanceToLine(x, kGridTextureSize) < kBorderWidth
                || distanceToLine(y, kGridTextureSize) < kBorderWidth) {
                value = border;
            }
            std::uint8_t* pixel = &texture.pixels[static_cast<std::size_t>((y * kGridTextureSize + x) * kChannels)];
            pixel[0] = value;
            pixel[1] = value;
            pixel[2] = value;
            pixel[3] = kOpaque;
        }
    }

    return texture;
}

std::span<const BuiltinTexture> builtinTextures()
{
    static const BuiltinTexture textures[] = {
        {builtin::kGrid1mTexture, "Grid 1m", &lightGrid},
        {builtin::kGrid1mDarkTexture, "Grid 1m Dark", &darkGrid},
        {builtin::kUiRoundedTexture, "UI Rounded", &makeRoundedSprite},
        {builtin::kUiFieldTexture, "UI Field", &makeFieldSprite},
        {builtin::kUiCheckmarkTexture, "UI Checkmark", &makeCheckmarkSprite},
        {builtin::kUiKnobTexture, "UI Knob", &makeKnobSprite},
        {builtin::kUiArrowTexture, "UI Arrow", &makeArrowSprite},
        {builtin::kUiSoftCircleTexture, "UI Soft Circle", &makeSoftCircleSprite},
        {builtin::kEngineLogoTexture, "Engine Logo", &makeEngineLogoSprite},
        {builtin::kDefaultParticleTexture, "Default Particle", &makeParticleSprite},
        {builtin::kLensDirtTexture, "Lens Dirt", &makeLensDirtTexture},
        {builtin::kLensStarburstTexture, "Lens Starburst", &makeLensStarburstTexture},
    };

    return textures;
}

} // namespace yqlora
