#include <doctest/doctest.h>

#include <yqlora/import/ImpostorFile.hpp>
#include <yqlora/material/MaterialData.hpp>
#include <yqlora/render/ImpostorData.hpp>
#include <yqlora/resource/BuiltinResources.hpp>

#include <cmath>
#include <vector>

using namespace yqlora;

namespace {

constexpr float kTolerance = 1e-4f;

// Направления по сфере: шаг по углам, полюса и горизонт включены.
std::vector<Vec3> sphereDirections(bool hemisphere)
{
    std::vector<Vec3> directions;
    constexpr int kSteps = 12;
    for (int a = 0; a <= kSteps; ++a) {
        const float elevation = glm::pi<float>() * (static_cast<float>(a) / kSteps - 0.5f);
        if (hemisphere && elevation < 0.0f) {
            continue;
        }
        for (int b = 0; b < kSteps; ++b) {
            const float azimuth = glm::two_pi<float>() * static_cast<float>(b) / kSteps;
            directions.emplace_back(
                std::cos(elevation) * std::cos(azimuth),
                std::sin(elevation),
                std::cos(elevation) * std::sin(azimuth)
            );
        }
    }

    return directions;
}

TextureData atlas(int side, PixelFormat format, int bytesPerPixel)
{
    return {
        .width = side,
        .height = side,
        .format = format,
        .pixels = std::vector<std::uint8_t>(static_cast<std::size_t>(side * side * bytesPerPixel)),
    };
}

} // namespace

TEST_CASE("Impostors: octahedral directions round-trip over the hemisphere and the sphere")
{
    for (const bool hemisphere : {true, false}) {
        for (const Vec3& direction : sphereDirections(hemisphere)) {
            const Vec2 uv = impostorUv(direction, hemisphere);
            CHECK(uv.x >= -kTolerance);
            CHECK(uv.y <= 1.0f + kTolerance);
            const Vec3 back = impostorDirection(uv, hemisphere);
            CHECK(glm::length(back - direction) < 1e-3f);
        }
    }
    // Середина квадрата - взгляд сверху; у полусферы край - горизонт, у
    // сферы угол - взгляд снизу.
    CHECK(glm::length(impostorDirection(Vec2(0.5f), true) - Vec3(0.0f, 1.0f, 0.0f)) < kTolerance);
    CHECK(glm::length(impostorDirection(Vec2(0.5f), false) - Vec3(0.0f, 1.0f, 0.0f)) < kTolerance);
    CHECK(std::abs(impostorDirection(Vec2(1.0f, 0.3f), true).y) < kTolerance);
    CHECK(std::abs(impostorDirection(Vec2(0.0f, 0.0f), false).y + 1.0f) < kTolerance);
    // Взгляд снизу у полусферы прижимается к горизонту.
    CHECK(impostorDirection(impostorUv(Vec3(0.3f, -0.9f, 0.1f), true), true).y < kTolerance);
}

TEST_CASE("Impostors: a frame basis is orthonormal, up along +Y, and points at the viewer")
{
    for (const Vec3& direction : sphereDirections(false)) {
        const Mat3 basis = impostorFrameBasis(direction);
        CHECK(std::abs(glm::dot(basis[0], basis[1])) < kTolerance);
        CHECK(std::abs(glm::length(basis[0]) - 1.0f) < kTolerance);
        CHECK(glm::length(basis[2] - direction) < kTolerance);
        if (std::abs(direction.y) < 0.9f) {
            CHECK(basis[1].y > 0.0f);
        }
    }
    // Центр сферы - в середине кадра, сфера целиком внутри по глубине.
    const Vec3 center(1.0f, 2.0f, 3.0f);
    const Vec3 direction = glm::normalize(Vec3(1.0f, 0.5f, 0.0f));
    const Mat4 frame = impostorFrameProjection(2.0f) * impostorFrameView(center, 2.0f, direction);
    const Vec4 middle = frame * Vec4(center, 1.0f);
    CHECK(std::abs(middle.x) < kTolerance);
    CHECK(std::abs(middle.y) < kTolerance);
    const Vec4 near = frame * Vec4(center + direction * 2.0f, 1.0f);
    const Vec4 far = frame * Vec4(center - direction * 2.0f, 1.0f);
    CHECK(near.z >= -kTolerance);
    CHECK(far.z <= 1.0f + kTolerance);
    CHECK(near.z < far.z);
}

TEST_CASE("Impostors: dilation spreads covered pixels into empty ones inside each frame only")
{
    constexpr int kSide = 8;
    constexpr int kFrame = 4;
    constexpr int kBytes = 4;
    std::vector<std::uint8_t> color(kSide * kSide * kBytes, 0);
    // Один покрытый красный пиксель в кадре (0, 0) у его правого края.
    const auto at = [](int x, int y) {
        return static_cast<std::size_t>((y * kSide + x) * kBytes);
    };
    color[at(3, 1)] = 255;
    color[at(3, 1) + 3] = 255;
    const std::vector<std::uint8_t> coverage = color;
    dilateImpostorAtlas(color, coverage, kSide, kFrame, kBytes, kImpostorDilation, true);

    CHECK(color[at(0, 3)] == 255);
    CHECK(color[at(0, 3) + 3] == 0);
    // Соседний кадр не тронут.
    CHECK(color[at(4, 1)] == 0);
}

TEST_CASE("Impostors: the file holds the impostor, its material and atlases, and reads back linked")
{
    constexpr int kFrames = 2;
    constexpr int kFrameSize = 16;
    constexpr int kSide = kFrames * kFrameSize;
    ImpostorBake bake;
    bake.data = {
        .frames = kFrames,
        .frameSize = kFrameSize,
        .hemisphere = false,
        .center = Vec3(0.0f, 1.0f, 0.0f),
        .radius = 2.0f
    };
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::Color)] = atlas(kSide, PixelFormat::Rgba8, 4);
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::NormalDepth)] = atlas(kSide, PixelFormat::Rgba8, 4);
    bake.atlases[static_cast<std::size_t>(ImpostorChannel::Surface)] = atlas(kSide, PixelFormat::Rgba8, 4);
    const auto bytes = impostorFileBytes(bake);
    REQUIRE(bytes);

    const ImpostorLoader loader;
    const LoadResult loaded = loader.load({
        .file = "tree.glb.yimpostor",
        .bytes = {reinterpret_cast<const char*>(bytes->data()), bytes->size()},
    });
    REQUIRE(loaded.error.empty());
    // Импостер, три атласа (свечения нет) и материал.
    REQUIRE(loaded.resources.size() == 5);
    const LoadedResource& impostor = loaded.resources.front();
    CHECK(impostor.key.empty());
    CHECK(impostor.kind == ImpostorData::kResourceKind);
    const auto& data = *static_cast<const ImpostorData*>(impostor.data.get());
    CHECK(data.frames == kFrames);
    CHECK(data.frameSize == kFrameSize);
    CHECK_FALSE(data.hemisphere);
    CHECK(data.radius == 2.0f);
    REQUIRE(impostor.links.size() == 1);
    CHECK(impostor.links.front().key == kImpostorMaterialKey);

    const LoadedResource& material = loaded.resources.back();
    CHECK(material.kind == MaterialData::kResourceKind);
    const auto& materialData = *static_cast<const MaterialData*>(material.data.get());
    CHECK(materialData.shader == builtin::kImpostorShader);
    CHECK(materialData.values.at(std::string(kImpostorFramesField)) == std::vector<float>{2.0f});
    CHECK(material.links.size() == 3);
    for (std::size_t i = 1; i + 1 < loaded.resources.size(); ++i) {
        const auto& texture = *static_cast<const TextureData*>(loaded.resources[i].data.get());
        CHECK(texture.width == kSide);
        CHECK(texture.mipLevels > 1);
    }

    CHECK_FALSE(loader.load({.file = "broken.yimpostor", .bytes = "not an impostor"}).error.empty());
}
