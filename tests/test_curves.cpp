#include <doctest/doctest.h>

#include <yqlora/math/Curve.hpp>
#include <yqlora/math/Gradient.hpp>
#include <yqlora/reflection/PropertyJson.hpp>

using namespace yqlora;

namespace {

CurveKey key(float time, float value, CurveTangent tangent = CurveTangent::Auto)
{
    return {.time = time, .value = value, .tangent = tangent};
}

} // namespace

TEST_CASE("Curve: no keys is 0, one key holds its value, outside the keys the ends hold")
{
    CHECK(evaluate(Curve{}, 0.5f) == 0.0f);
    CHECK(evaluate(constantCurve(3.0f), -10.0f) == 3.0f);
    CHECK(evaluate(constantCurve(3.0f), 10.0f) == 3.0f);
    const Curve curve{.keys = {key(0.0f, 1.0f), key(1.0f, 2.0f)}};
    CHECK(evaluate(curve, -1.0f) == 1.0f);
    CHECK(evaluate(curve, 2.0f) == 2.0f);
    CHECK(evaluate(curve, 0.0f) == 1.0f);
    CHECK(evaluate(curve, 1.0f) == 2.0f);
}

TEST_CASE("Curve: Linear goes straight, Constant steps, Free follows its slopes")
{
    const Curve linear{.keys = {key(0.0f, 0.0f, CurveTangent::Linear), key(2.0f, 4.0f, CurveTangent::Linear)}};
    CHECK(evaluate(linear, 0.5f) == doctest::Approx(1.0f));
    CHECK(evaluate(linear, 1.5f) == doctest::Approx(3.0f));

    const Curve step{.keys = {key(0.0f, 1.0f, CurveTangent::Constant), key(1.0f, 5.0f)}};
    CHECK(evaluate(step, 0.99f) == 1.0f);
    CHECK(evaluate(step, 1.0f) == 5.0f);

    // Плоские касательные: середина - ровно посередине, у концов - медленно.
    Curve flat{.keys = {key(0.0f, 0.0f, CurveTangent::Free), key(1.0f, 1.0f, CurveTangent::Free)}};
    CHECK(evaluate(flat, 0.5f) == doctest::Approx(0.5f));
    CHECK(evaluate(flat, 0.1f) < 0.1f);
    flat.keys[0].outSlope = 4.0f;
    CHECK(evaluate(flat, 0.1f) > 0.1f);
}

TEST_CASE("Curve: Auto is smooth through the neighbours and does not overshoot a peak")
{
    const Curve ramp{.keys = {key(0.0f, 0.0f), key(1.0f, 1.0f), key(2.0f, 2.0f)}};
    // Ключи на одной прямой: кривая - та же прямая.
    CHECK(evaluate(ramp, 0.5f) == doctest::Approx(0.5f));
    CHECK(evaluate(ramp, 1.5f) == doctest::Approx(1.5f));
    CHECK(outSlopeOf(ramp, 1) == doctest::Approx(1.0f));

    const Curve peak{.keys = {key(0.0f, 0.0f), key(1.0f, 1.0f), key(2.0f, 0.0f)}};
    CHECK(outSlopeOf(peak, 1) == 0.0f);
    for (float t = 0.0f; t <= 2.0f; t += 0.05f) {
        CHECK(evaluate(peak, t) <= 1.0f + 1e-6f);
    }
}

TEST_CASE("Curve: keys sort by time, the record goes to JSON and back")
{
    Curve curve{.keys = {key(1.0f, 2.0f), key(0.0f, 1.0f, CurveTangent::Free)}};
    sortKeys(curve);
    CHECK(curve.keys.front().time == 0.0f);
    const auto back = recordFromJson<Curve>(recordToJson(curve));
    REQUIRE(back);
    CHECK(*back == curve);
}

TEST_CASE("Gradient: colours blend in linear RGB, alpha apart, Fixed steps")
{
    Gradient gradient{
        .colors = {{0.0f, Vec3(1.0f, 0.0f, 0.0f)}, {1.0f, Vec3(0.0f, 0.0f, 1.0f)}},
        .alphas = {{0.0f, 1.0f}, {0.5f, 0.0f}},
    };
    const Vec4 middle = evaluate(gradient, 0.5f);
    CHECK(middle.r == doctest::Approx(0.5f));
    CHECK(middle.b == doctest::Approx(0.5f));
    CHECK(middle.a == doctest::Approx(0.0f));
    CHECK(evaluate(gradient, 0.25f).a == doctest::Approx(0.5f));
    CHECK(evaluate(gradient, 2.0f) == Vec4(0.0f, 0.0f, 1.0f, 0.0f));

    gradient.mode = GradientMode::Fixed;
    CHECK(evaluate(gradient, 0.9f).r == 1.0f);
    CHECK(evaluate(gradient, 0.9f).a == 0.0f);

    CHECK(evaluate(Gradient{}, 0.3f) == Vec4(1.0f));
    const auto back = recordFromJson<Gradient>(recordToJson(gradient));
    REQUIRE(back);
    CHECK(*back == gradient);
}
