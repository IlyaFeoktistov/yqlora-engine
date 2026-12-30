#include "EngineRegistry.hpp"
#include "TestFiles.hpp"

#include <doctest/doctest.h>
#include <yqlora/noise/NoiseFile.hpp>
#include <yqlora/noise/NoiseTexture.hpp>
#include <yqlora/project/Project.hpp>
#include <yqlora/resource/EngineLoaders.hpp>
#include <yqlora/resource/ResourceCache.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

using namespace yqlora;
namespace fs = std::filesystem;

namespace {

constexpr int kSide = 64;
constexpr std::uint8_t kFull = 255;

std::uint8_t channel(const TextureData& texture, int x, int y, int c)
{
    return texture.pixels
        [(static_cast<std::size_t>(y) * static_cast<std::size_t>(texture.width) + static_cast<std::size_t>(x)) * 4
         + static_cast<std::size_t>(c)];
}

int difference(std::uint8_t a, std::uint8_t b)
{
    return std::abs(static_cast<int>(a) - static_cast<int>(b));
}

NoiseTextureSettings squareTexture(NoiseSettings settings)
{
    return {.settings = settings, .width = kSide, .height = kSide};
}

const NoiseSettings kHills{.kind = NoiseKind::Perlin, .seed = 4, .frequency = 0.08f, .fractal = NoiseFractal::FBm};

struct Fixture {
    Fixture()
    {
        directory = test::freshDirectory("noise_resources");
        REQUIRE(writeNoiseFile(directory / "hills.ynoise", kHills));
        REQUIRE(Project::create(directory, "Game", registry));
        project.emplace(*Project::open(directory, registry));
        noise = project->resources().id("hills.ynoise");
        REQUIRE(noise != 0);
        NoiseTextureSettings texture = squareTexture({});
        texture.noise.id = noise;
        REQUIRE(writeNoiseTextureFile(directory / "hills.ynoisetex", texture));
        REQUIRE(project->resources().add("hills.ynoisetex") != 0);
        addEngineLoaders(cache);
        cache.setMetaPolicy(MetaPolicy::Import);
        cache.setProject(&*project);
        textureId = project->resources().id("hills.ynoisetex");
        REQUIRE(textureId != 0);
    }

    test::EngineRegistry registry;
    fs::path directory;
    std::optional<Project> project;
    ResourceCache cache;
    ResourceId noise = 0;
    ResourceId textureId = 0;
};

} // namespace

TEST_CASE("NoiseTexture: the image has the size asked for, within the limit")
{
    NoiseTextureSettings settings = squareTexture(kHills);
    settings.width = 40;
    settings.height = 24;
    const TextureData texture = buildNoiseTexture(settings, Noise(kHills));
    CHECK(texture.width == 40);
    CHECK(texture.height == 24);
    CHECK(texture.format == PixelFormat::Rgba8);
    CHECK(texture.pixels.size() == 40u * 24u * 4u);

    settings.width = kMaxNoiseTextureSize + 1;
    settings.height = 0;
    const TextureData limited = buildNoiseTexture(settings, Noise(kHills));
    CHECK(limited.width == kMaxNoiseTextureSize);
    CHECK(limited.height == 1);
}

TEST_CASE("NoiseTexture: normalize stretches the values to 0 and 1, invert flips them")
{
    const TextureData texture = buildNoiseTexture(squareTexture(kHills), Noise(kHills));
    const auto [lowest, highest] = std::ranges::minmax(texture.pixels);
    CHECK(lowest == 0);
    CHECK(highest == kFull);
    CHECK(channel(texture, 5, 7, 0) == channel(texture, 5, 7, 2));

    NoiseTextureSettings inverted = squareTexture(kHills);
    inverted.invert = true;
    const TextureData flipped = buildNoiseTexture(inverted, Noise(kHills));
    CHECK(channel(flipped, 5, 7, 0) == kFull - channel(texture, 5, 7, 0));

    NoiseTextureSettings raw = squareTexture(kHills);
    raw.normalize = false;
    const Noise noise(kHills);
    const TextureData unscaled = buildNoiseTexture(raw, noise);
    const float expected = (noise.sample(9.0f, 3.0f) * 0.5f + 0.5f) * 255.0f;
    CHECK(std::abs(static_cast<float>(channel(unscaled, 9, 3, 0)) - expected) <= 0.5f);
}

TEST_CASE("NoiseTexture: a seamless image continues from each edge into the opposite one")
{
    NoiseTextureSettings settings = squareTexture(kHills);
    settings.seamless = true;
    settings.seamlessBlend = 0.25f;
    const TextureData texture = buildNoiseTexture(settings, Noise(kHills));

    // Шов не круче самого крутого шага между соседями внутри картинки.
    int steepestInside = 0;
    int steepestSeam = 0;
    for (int i = 0; i < kSide; ++i) {
        for (int j = 0; j + 1 < kSide; ++j) {
            steepestInside = std::max(
                steepestInside,
                difference(channel(texture, j, i, 0), channel(texture, j + 1, i, 0))
            );
            steepestInside = std::max(
                steepestInside,
                difference(channel(texture, i, j, 0), channel(texture, i, j + 1, 0))
            );
        }
        steepestSeam = std::max(steepestSeam, difference(channel(texture, kSide - 1, i, 0), channel(texture, 0, i, 0)));
        steepestSeam = std::max(steepestSeam, difference(channel(texture, i, kSide - 1, 0), channel(texture, i, 0, 0)));
    }
    CHECK(steepestSeam <= steepestInside);

    // Без бесшовности края - просто разные места шума.
    const TextureData plain = buildNoiseTexture(squareTexture(kHills), Noise(kHills));
    int plainSeam = 0;
    for (int i = 0; i < kSide; ++i) {
        plainSeam = std::max(plainSeam, difference(channel(plain, kSide - 1, i, 0), channel(plain, 0, i, 0)));
    }
    CHECK(plainSeam > steepestInside);
}

TEST_CASE("NoiseTexture: the normal map of a flat noise points straight out, a slope tilts it")
{
    const NoiseSettings flat{.frequency = 0.0f};
    NoiseTextureSettings settings = squareTexture(flat);
    settings.mapType = NoiseTextureMap::NormalMap;
    settings.colorSpace = ColorSpace::Srgb;
    const TextureData texture = buildNoiseTexture(settings, Noise(flat));
    CHECK(texture.sampling.colorSpace == ColorSpace::Linear);
    for (const auto& [x, y] : {std::pair{0, 0}, std::pair{31, 17}, std::pair{63, 63}}) {
        CHECK(channel(texture, x, y, 0) == 128);
        CHECK(channel(texture, x, y, 1) == 128);
        CHECK(channel(texture, x, y, 2) == kFull);
    }

    settings.settings = kHills;
    const TextureData hills = buildNoiseTexture(settings, Noise(kHills));
    int tilted = 0;
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            tilted += channel(hills, x, y, 2) < kFull - 1 ? 1 : 0;
        }
    }
    CHECK(tilted > kSide * kSide / 2);
}

TEST_CASE("NoiseTexture: the file keeps either a shared noise or settings of its own, never both")
{
    NoiseTextureSettings own = squareTexture(kHills);
    own.seamless = true;
    const nlohmann::json ownJson = noiseTextureToJson(own);
    CHECK(ownJson.contains("settings"));
    CHECK_FALSE(ownJson.contains("noise"));
    std::string error;
    const auto back = noiseTextureFromJson(ownJson, error);
    REQUIRE(back);
    CHECK(*back == own);

    NoiseTextureSettings shared = squareTexture({});
    shared.noise.id = 0x4c1e07a95b3d2f60;
    const nlohmann::json sharedJson = noiseTextureToJson(shared);
    CHECK_FALSE(sharedJson.contains("settings"));
    CHECK(noiseTextureFromJson(sharedJson, error));

    nlohmann::json both = sharedJson;
    both["settings"] = ownJson["settings"];
    CHECK_FALSE(noiseTextureFromJson(both, error));
    CHECK_FALSE(error.empty());
}

TEST_CASE("Noise: a .ynoise file goes through JSON and back")
{
    std::string error;
    const auto back = noiseFromJson(noiseToJson(kHills), error);
    REQUIRE(back);
    CHECK(*back == kHills);
    CHECK_FALSE(noiseFromJson(nlohmann::json::array(), error));
}

TEST_CASE_FIXTURE(Fixture, "NoiseTexture: a texture of a shared noise is a texture, and a changed noise rebuilds it")
{
    CHECK(kinds::fitsKind(cache.kindOf("hills.ynoisetex"), TextureAsset::kResourceKind));
    CHECK(cache.find<NoiseData>(noise)->settings == kHills);
    const auto first = cache.get<TextureData>(textureId);
    REQUIRE(first);
    const TextureData expected = buildNoiseTexture(squareTexture(kHills), Noise(kHills));
    CHECK(first.data->pixels == expected.pixels);

    NoiseSettings changed = kHills;
    changed.seed = 99;
    test::rewriteFile(directory / "hills.ynoise", noiseToJson(changed).dump());
    CHECK(cache.reloadChanged() == 2);
    const auto second = cache.get<TextureData>(textureId);
    REQUIRE(second);
    CHECK(second.revision > first.revision);
    CHECK(second.data->pixels == buildNoiseTexture(squareTexture(changed), Noise(changed)).pixels);
}
