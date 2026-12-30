#include <doctest/doctest.h>

#include <yqlora/math/Noise.hpp>
#include <yqlora/reflection/EnumNames.hpp>
#include <yqlora/reflection/PropertyJson.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

using namespace yqlora;

namespace {

constexpr int kGridSide = 24;
constexpr float kGridStep = 7.3f;

// Точки сетки 3D с нецелым шагом: целые координаты у некоторых видов дают
// одни нули.
std::vector<Vec3> gridPoints()
{
    std::vector<Vec3> points;
    for (int x = 0; x < kGridSide; ++x) {
        for (int y = 0; y < kGridSide; ++y) {
            points.emplace_back(
                static_cast<float>(x) * kGridStep,
                static_cast<float>(y) * kGridStep,
                static_cast<float>(x - y) * kGridStep
            );
        }
    }

    return points;
}

constexpr std::array kAllKinds{
    NoiseKind::OpenSimplex2,
    NoiseKind::OpenSimplex2S,
    NoiseKind::Cellular,
    NoiseKind::Perlin,
    NoiseKind::ValueCubic,
    NoiseKind::Value,
};

} // namespace

TEST_CASE("Noise: the same settings give the same values twice, another seed changes them")
{
    const NoiseSettings
        settings{.kind = NoiseKind::Perlin, .seed = 7, .frequency = 0.05f, .fractal = NoiseFractal::FBm};
    const Noise first(settings);
    const Noise second(settings);
    NoiseSettings reseeded = settings;
    reseeded.seed = 8;
    const Noise other(reseeded);

    int differing = 0;
    for (const Vec3& point : gridPoints()) {
        CHECK(first.sample(point) == second.sample(point));
        CHECK(first.sample(point.x, point.y) == second.sample(point.x, point.y));
        differing += first.sample(point) != other.sample(point) ? 1 : 0;
    }
    CHECK(differing > kGridSide * kGridSide / 2);
}

TEST_CASE("Noise: every kind, fractal and warp stays in [-1, 1] and is not flat")
{
    constexpr std::array kFractals{NoiseFractal::None, NoiseFractal::FBm, NoiseFractal::Ridged, NoiseFractal::PingPong};
    for (const NoiseKind kind : kAllKinds) {
        for (const NoiseFractal fractal : kFractals) {
            const std::string kindName(enumName(kind));
            const std::string fractalName(enumName(fractal));
            CAPTURE(kindName);
            CAPTURE(fractalName);
            const Noise noise({
                .kind = kind,
                .seed = 3,
                .frequency = 0.03f,
                .fractal = fractal,
                .octaves = 4,
                .warp = NoiseWarp::OpenSimplex2,
                .warpFractal = NoiseWarpFractal::Progressive,
            });
            float lowest = 1.0f;
            float highest = -1.0f;
            for (const Vec3& point : gridPoints()) {
                for (const float value : {noise.sample(point), noise.sample(point.x, point.z)}) {
                    lowest = std::min(lowest, value);
                    highest = std::max(highest, value);
                }
            }
            CHECK(lowest >= -1.0f);
            CHECK(highest <= 1.0f);
            CHECK(highest - lowest > 0.1f);
        }
    }
}

TEST_CASE("Noise: offset shifts the noise without changing it")
{
    const NoiseSettings plain{.kind = NoiseKind::OpenSimplex2S, .seed = 11, .frequency = 0.04f};
    NoiseSettings shiftedSettings = plain;
    shiftedSettings.offset = Vec3(13.5f, -4.25f, 30.0f);
    const Noise noise(plain);
    const Noise shifted(shiftedSettings);

    for (const Vec3& point : gridPoints()) {
        CHECK(shifted.sample(point) == doctest::Approx(noise.sample(point + shiftedSettings.offset)).epsilon(1e-4));
        const Vec2 flat(point.x, point.y);
        CHECK(shifted.sample(flat) == doctest::Approx(noise.sample(flat + Vec2(shiftedSettings.offset))).epsilon(1e-4));
    }
}

TEST_CASE("Noise: warp moves the points the noise is taken at, without warp they stay")
{
    const NoiseSettings settings{.kind = NoiseKind::Perlin, .seed = 5, .frequency = 0.02f};
    const Noise plain(settings);
    NoiseSettings warpedSettings = settings;
    warpedSettings.warp = NoiseWarp::BasicGrid;
    const Noise warped(warpedSettings);

    int moved = 0;
    for (const Vec3& point : gridPoints()) {
        CHECK(plain.warp(point) == point);
        const Vec3 target = warped.warp(point);
        moved += target != point ? 1 : 0;
        CHECK(warped.sample(point) == plain.sample(target));
    }
    CHECK(moved > kGridSide * kGridSide / 2);
}

TEST_CASE("Noise: setSettings replaces every setting, copies keep their own")
{
    Noise noise({.seed = 1});
    const Noise copy = noise;
    const NoiseSettings changed{.kind = NoiseKind::Cellular, .seed = 2, .frequency = 0.1f};
    noise.setSettings(changed);

    CHECK(noise.settings() == changed);
    CHECK(copy.settings().seed == 1);
    const Vec3 point(3.3f, 1.7f, 9.1f);
    CHECK(noise.sample(point) == Noise(changed).sample(point));
    CHECK(copy.sample(point) == Noise({.seed = 1}).sample(point));
}

TEST_CASE("Noise: NoiseSettings goes through JSON and back, enums by name")
{
    const NoiseSettings settings{
        .kind = NoiseKind::Cellular,
        .seed = 42,
        .frequency = 0.2f,
        .offset = Vec3(1.0f, 2.0f, 3.0f),
        .fractal = NoiseFractal::Ridged,
        .octaves = 6,
        .cellularDistance = CellularDistance::Manhattan,
        .cellularReturn = CellularReturn::Distance2Div,
        .warp = NoiseWarp::OpenSimplex2Reduced,
        .warpFractal = NoiseWarpFractal::Independent,
    };
    const nlohmann::json json = recordToJson(settings);

    CHECK(json["kind"] == "Cellular");
    CHECK(json["cellularReturn"] == "Distance2Div");
    const auto back = recordFromJson<NoiseSettings>(json);
    REQUIRE(back);
    CHECK(*back == settings);
}
