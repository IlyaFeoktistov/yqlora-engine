#include "yqlora/render/ColorGrading.hpp"

#include "yqlora/math/Half.hpp"
#include "yqlora/render/ColorLut.hpp"
#include "yqlora/render/FrameData.hpp"
#include "yqlora/rhi/Device.hpp"

#include <span>

#include <algorithm>
#include <cmath>

namespace yqlora {

namespace {

constexpr float kMiddleGrey = 0.18f;
constexpr float kDegreesPerTurn = 360.0f;

// Баланс белого в пространстве колбочек LMS (так считает Unity по CIE):
// сдвиг белой точки D65 по оси тёплый-холодный и по оси зелёный-пурпурный.
const Mat3 kLinearToLms = glm::transpose(Mat3(
    3.90405e-1f,
    5.49941e-1f,
    8.92632e-3f,
    7.08416e-2f,
    9.63172e-1f,
    1.35775e-3f,
    2.31082e-2f,
    1.28021e-1f,
    9.36245e-1f
));
const Mat3 kLmsToLinear = glm::inverse(kLinearToLms);
constexpr Vec3 kD65Lms{0.949237f, 1.03542f, 1.08728f};
constexpr float kBalanceScale = 60.0f;
constexpr float kD65X = 0.31271f;

Vec3 lmsOfChromaticity(float x, float y)
{
    const float X = x / y;
    const float Z = (1.0f - x - y) / y;

    return {
        0.7328f * X + 0.4296f - 0.1624f * Z,
        -0.7036f * X + 1.6975f + 0.0061f * Z,
        0.0030f * X + 0.0136f + 0.9834f * Z,
    };
}

Vec3 whiteBalance(const Vec3& linear, float temperature, float tint)
{
    const float t1 = temperature / kBalanceScale;
    const float t2 = tint / kBalanceScale;
    const float x = kD65X - t1 * (t1 < 0.0f ? 0.1f : 0.05f);
    const float y = 2.87f * x - 3.0f * x * x - 0.27509507f + t2 * 0.05f;
    const Vec3 balance = kD65Lms / lmsOfChromaticity(x, y);

    return kLmsToLinear * (kLinearToLms * linear * balance);
}

Vec3 rgbToHsv(const Vec3& c)
{
    const float high = std::max({c.r, c.g, c.b});
    const float low = std::min({c.r, c.g, c.b});
    const float delta = high - low;
    float hue = 0.0f;
    if (delta > 1e-6f) {
        if (high == c.r) {
            hue = std::fmod((c.g - c.b) / delta, 6.0f);
        } else if (high == c.g) {
            hue = (c.b - c.r) / delta + 2.0f;
        } else {
            hue = (c.r - c.g) / delta + 4.0f;
        }
        hue /= 6.0f;
        if (hue < 0.0f) {
            hue += 1.0f;
        }
    }

    return {hue, high > 1e-6f ? delta / high : 0.0f, high};
}

Vec3 hsvToRgb(const Vec3& hsv)
{
    const Vec3 k(1.0f, 2.0f / 3.0f, 1.0f / 3.0f);
    const Vec3 p = glm::abs(glm::fract(Vec3(hsv.x) + k) * 6.0f - Vec3(3.0f));

    return hsv.z * glm::mix(Vec3(1.0f), glm::clamp(p - Vec3(1.0f), 0.0f, 1.0f), hsv.y);
}

} // namespace

Vec3 gradeColor(const ColorGrading& settings, const ColorLutData* cube, const Vec3& encoded)
{
    Vec3 color = math::srgbToLinear(encoded);
    if (settings.temperature != 0.0f || settings.tint != 0.0f) {
        color = whiteBalance(color, settings.temperature, settings.tint);
    }
    color *= std::exp2(settings.postExposure);
    if (settings.contrast != 1.0f) {
        color = glm::pow(glm::max(color, Vec3(0.0f)) / kMiddleGrey, Vec3(settings.contrast)) * kMiddleGrey;
    }
    if (settings.lift != Vec3(0.0f) || settings.gain != Vec3(1.0f) || settings.gamma != Vec3(1.0f)) {
        color = settings.gain * (color + settings.lift * (Vec3(1.0f) - color));
        color = glm::pow(glm::max(color, Vec3(0.0f)), Vec3(1.0f) / glm::max(settings.gamma, Vec3(1e-3f)));
    }
    if (settings.hueShift != 0.0f) {
        Vec3 hsv = rgbToHsv(glm::max(color, Vec3(0.0f)));
        hsv.x = glm::fract(hsv.x + settings.hueShift / kDegreesPerTurn);
        color = hsvToRgb(hsv);
    }
    if (settings.saturation != 1.0f) {
        const float luma = math::luminance(color);
        color = Vec3(luma) + (color - Vec3(luma)) * settings.saturation;
    }
    Vec3 result = math::linearToSrgb(glm::clamp(color, 0.0f, 1.0f));
    if (!settings.curve.keys.empty()) {
        for (int channel = 0; channel < 3; ++channel) {
            result[channel] = std::clamp(evaluate(settings.curve, result[channel]), 0.0f, 1.0f);
        }
    }
    if (cube) {
        result = glm::mix(result, sampleColorLut(*cube, result), std::clamp(settings.lutIntensity, 0.0f, 1.0f));
    }

    return result;
}

std::vector<Vec4> bakeColorGrading(const ColorGrading& settings, const ColorLutData* cube, int size)
{
    std::vector<Vec4> table;
    table.reserve(static_cast<std::size_t>(size) * size * size);
    const float last = static_cast<float>(size - 1);
    for (int b = 0; b < size; ++b) {
        for (int g = 0; g < size; ++g) {
            for (int r = 0; r < size; ++r) {
                const Vec3 encoded(float(r) / last, float(g) / last, float(b) / last);
                table.emplace_back(gradeColor(settings, cube, encoded), 1.0f);
            }
        }
    }

    return table;
}

namespace {

std::unique_ptr<rhi::Texture> lutTexture(rhi::Device& device, const std::vector<Vec4>& table, int size)
{
    std::vector<std::uint16_t> halves;
    halves.reserve(table.size() * 4);
    for (const Vec4& value : table) {
        for (int channel = 0; channel < 4; ++channel) {
            halves.push_back(math::toHalf(value[channel]));
        }
    }

    return device.createTexture(
        {
            .width = size,
            .height = size,
            .format = rhi::Format::Rgba16Float,
            .volume = true,
            .depth = size,
        },
        std::as_bytes(std::span(halves))
    );
}

// Наименьшая таблица: два узла на ось, цвета не меняет.
constexpr int kIdentitySize = 2;

} // namespace

GradingLutTexture::GradingLutTexture(rhi::Device& device)
    : m_device(device)
    , m_identity(lutTexture(device, bakeColorGrading({}, nullptr, kIdentitySize), kIdentitySize))
{
}

GradingLutTexture::~GradingLutTexture() = default;

const rhi::Texture& GradingLutTexture::texture(const ColorGrading& settings, const FrameColorLut& cube)
{
    const ColorLutData* data = settings.lut.id != 0 ? cube.data : nullptr;
    const ResourceId cubeId = data ? cube.id : 0;
    const std::uint64_t cubeRevision = data ? cube.revision : 0;
    if (!m_texture || settings != m_settings || cubeId != m_cubeId || cubeRevision != m_cubeRevision) {
        m_texture = lutTexture(m_device, bakeColorGrading(settings, data), kGradingLutSize);
        m_settings = settings;
        m_cubeId = cubeId;
        m_cubeRevision = cubeRevision;
    }

    return *m_texture;
}

} // namespace yqlora
