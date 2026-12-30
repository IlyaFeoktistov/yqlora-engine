#include "yqlora/import/ImpostorFile.hpp"

#include "yqlora/import/TexturePrepare.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/resource/BuiltinResources.hpp"
#include "yqlora/resource/CookedFormat.hpp"

#include <array>
#include <cstring>
#include <memory>

namespace yqlora {

namespace {

// Альфа покрытия выше половины - пиксель покрыт.
constexpr std::uint8_t kCoveredAlpha = 127;
constexpr int kRgba8Bytes = 4;
constexpr int kRgba16FloatBytes = 8;
constexpr int kAlphaByte = 3;

struct AtlasEntry {
    ImpostorChannel channel;
    std::string_view key;
    std::string_view map;
};

constexpr std::array<AtlasEntry, kImpostorChannels> kAtlases{{
    {ImpostorChannel::Color, kImpostorColorKey, kImpostorColorMap},
    {ImpostorChannel::NormalDepth, kImpostorNormalDepthKey, kImpostorNormalDepthMap},
    {ImpostorChannel::Surface, kImpostorSurfaceKey, kImpostorSurfaceMap},
    {ImpostorChannel::Emission, kImpostorEmissionKey, kImpostorEmissionMap},
}};

bool sameShape(const TextureData& atlas, int side, PixelFormat format, int bytesPerPixel)
{
    const auto expected = static_cast<std::size_t>(side) * static_cast<std::size_t>(side)
                          * static_cast<std::size_t>(bytesPerPixel);

    return atlas.width == side && atlas.height == side && atlas.format == format && atlas.pixels.size() == expected;
}

} // namespace

void dilateImpostorAtlas(
    std::vector<std::uint8_t>& atlas,
    const std::vector<std::uint8_t>& coverage,
    int side,
    int frameSize,
    int bytesPerPixel,
    int steps,
    bool keepAlpha
)
{
    const auto pixels = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    std::vector<bool> covered(pixels);
    for (std::size_t i = 0; i < pixels; ++i) {
        covered[i] = coverage[i * kRgba8Bytes + kAlphaByte] > kCoveredAlpha;
    }
    // Байты, которые протягиваются: с keepAlpha - цвет до байта альфы.
    const int channelBytes = keepAlpha ? kAlphaByte : bytesPerPixel;
    constexpr std::array<std::array<int, 2>, 8> kNeighbours{
        {{-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}}
    };
    for (int step = 0; step < steps; ++step) {
        std::vector<bool> next = covered;
        bool grew = false;
        for (int y = 0; y < side; ++y) {
            for (int x = 0; x < side; ++x) {
                const auto index = static_cast<std::size_t>(y) * static_cast<std::size_t>(side)
                                   + static_cast<std::size_t>(x);
                if (covered[index]) {
                    continue;
                }
                // Сосед того же кадра, покрытый к началу шага: его байты.
                const int frameX = x / frameSize;
                const int frameY = y / frameSize;
                for (const auto& [dx, dy] : kNeighbours) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= side || ny >= side || nx / frameSize != frameX
                        || ny / frameSize != frameY) {
                        continue;
                    }
                    const auto neighbour = static_cast<std::size_t>(ny) * static_cast<std::size_t>(side)
                                           + static_cast<std::size_t>(nx);
                    if (!covered[neighbour]) {
                        continue;
                    }
                    std::memcpy(
                        atlas.data() + index * static_cast<std::size_t>(bytesPerPixel),
                        atlas.data() + neighbour * static_cast<std::size_t>(bytesPerPixel),
                        static_cast<std::size_t>(channelBytes)
                    );
                    next[index] = true;
                    grew = true;
                    break;
                }
            }
        }
        covered = std::move(next);
        if (!grew) {
            break;
        }
    }
}

std::optional<std::vector<std::uint8_t>> impostorFileBytes(ImpostorBake bake)
{
    const ImpostorData& data = bake.data;
    const int side = data.frames * data.frameSize;
    const std::size_t colorIndex = static_cast<std::size_t>(ImpostorChannel::Color);
    const std::vector<std::uint8_t> coverage = bake.atlases[colorIndex].pixels;
    if (side <= 0 || !sameShape(bake.atlases[colorIndex], side, PixelFormat::Rgba8, kRgba8Bytes)) {
        return std::nullopt;
    }

    std::vector<LoadedResource> resources;
    auto material = std::make_shared<MaterialData>(MaterialData{
        .shader = builtin::kImpostorShader,
        .cull = MaterialCull::None,
    });
    material->values[std::string(kImpostorFramesField)] = {static_cast<float>(data.frames)};
    material->values[std::string(kImpostorHemisphereField)] = {data.hemisphere ? 1.0f : 0.0f};
    material->values[std::string(kImpostorCenterField)] = {data.center.x, data.center.y, data.center.z};
    material->values[std::string(kImpostorRadiusField)] = {data.radius};
    LoadedResource materialResource{
        .key = std::string(kImpostorMaterialKey),
        .kind = MaterialData::kResourceKind,
        .data = material,
    };
    for (const AtlasEntry& entry : kAtlases) {
        TextureData& atlas = bake.atlases[static_cast<std::size_t>(entry.channel)];
        if (atlas.pixels.empty() && entry.channel == ImpostorChannel::Emission) {
            continue;
        }
        const bool hdr = entry.channel == ImpostorChannel::Emission;
        const int bytesPerPixel = hdr ? kRgba16FloatBytes : kRgba8Bytes;
        if (!sameShape(atlas, side, hdr ? PixelFormat::Rgba16Float : PixelFormat::Rgba8, bytesPerPixel)) {
            return std::nullopt;
        }
        dilateImpostorAtlas(
            atlas.pixels,
            coverage,
            side,
            data.frameSize,
            bytesPerPixel,
            kImpostorDilation,
            entry.channel == ImpostorChannel::Color
        );
        atlas.sampling.mipmaps = true;
        atlas.sampling.wrap = TextureWrap::Clamp;
        prepareTexture(atlas, TextureUsage::Color, true);
        materialResource.links.push_back({std::string(entry.key), std::string(entry.map)});
        resources.push_back(makeLoadedResource(std::string(entry.key), std::move(atlas)));
    }
    LoadedResource impostor = makeLoadedResource(std::string(), data);
    impostor.links.push_back({std::string(kImpostorMaterialKey), std::string(kImpostorMaterialField)});
    resources.insert(resources.begin(), std::move(impostor));
    resources.push_back(std::move(materialResource));

    CookedFormats formats;
    addEngineCookedFormats(formats);
    ByteWriter writer;
    for (const char letter : kImpostorFileMagic) {
        writer.write(letter);
    }
    if (!writeCookedResources(formats, resources, writer)) {
        return std::nullopt;
    }

    return writer.take();
}

} // namespace yqlora
