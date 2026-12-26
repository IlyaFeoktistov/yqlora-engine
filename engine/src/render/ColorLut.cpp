#include "yqlora/render/ColorLut.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <sstream>

namespace yqlora {

namespace {

constexpr std::array<std::string_view, 1> kExtensions{kCubeLutFileExtension};
// Больше узлов в файлах не бывает, а меньше двух - не таблица.
constexpr int kMinCubeSize = 2;
constexpr int kMaxCubeSize = 256;

std::string_view trimmed(std::string_view line)
{
    const std::size_t first = line.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = line.find_last_not_of(" \t\r");

    return line.substr(first, last - first + 1);
}

bool readVec3(std::string_view text, Vec3& out)
{
    std::istringstream stream{std::string(text)};
    stream >> out.x >> out.y >> out.z;

    return !stream.fail();
}

} // namespace

Vec3 sampleColorLut(const ColorLutData& lut, const Vec3& color)
{
    if (lut.size < kMinCubeSize || lut.values.size() != std::size_t(lut.size) * lut.size * lut.size) {
        return color;
    }
    const Vec3 range = glm::max(lut.domainMax - lut.domainMin, Vec3(1e-6f));
    const Vec3 at = glm::clamp((color - lut.domainMin) / range, Vec3(0.0f), Vec3(1.0f)) * float(lut.size - 1);
    const glm::ivec3 low = glm::min(glm::ivec3(at), glm::ivec3(lut.size - 2));
    const Vec3 t = at - Vec3(low);
    const auto value = [&](int r, int g, int b) {
        return lut.values[static_cast<std::size_t>((b * lut.size + g) * lut.size + r)];
    };
    Vec3 result(0.0f);
    for (int corner = 0; corner < 8; ++corner) {
        const glm::ivec3 offset(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
        const Vec3 weight = glm::mix(Vec3(1.0f) - t, t, Vec3(offset));
        const glm::ivec3 node = low + offset;
        result += value(node.x, node.y, node.z) * (weight.x * weight.y * weight.z);
    }

    return result;
}

std::optional<ColorLutData> parseCubeLut(std::string_view text, std::string& error)
{
    ColorLutData lut;
    std::size_t start = 0;
    int lineNumber = 0;
    while (start <= text.size()) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        const std::string_view line = trimmed(text.substr(start, end - start));
        start = end + 1;
        ++lineNumber;
        if (line.empty() || line.front() == '#' || line.starts_with("TITLE")) {
            continue;
        }
        if (line.starts_with("LUT_1D_SIZE")) {
            error = "1D tables are not supported, only LUT_3D_SIZE";
            return std::nullopt;
        }
        if (line.starts_with("LUT_3D_SIZE")) {
            const std::string_view number = trimmed(line.substr(std::string_view("LUT_3D_SIZE").size()));
            std::from_chars(number.data(), number.data() + number.size(), lut.size);
            if (lut.size < kMinCubeSize || lut.size > kMaxCubeSize) {
                error = "LUT_3D_SIZE is out of " + std::to_string(kMinCubeSize) + ".." + std::to_string(kMaxCubeSize);
                return std::nullopt;
            }
            continue;
        }
        if (line.starts_with("DOMAIN_MIN") || line.starts_with("DOMAIN_MAX")) {
            Vec3& target = line.starts_with("DOMAIN_MIN") ? lut.domainMin : lut.domainMax;
            if (!readVec3(line.substr(std::string_view("DOMAIN_MIN").size()), target)) {
                error = "line " + std::to_string(lineNumber) + ": three numbers expected";
                return std::nullopt;
            }
            continue;
        }
        Vec3 value;
        if (!readVec3(line, value)) {
            error = "line " + std::to_string(lineNumber) + ": unknown line";
            return std::nullopt;
        }
        lut.values.push_back(value);
    }
    const std::size_t expected = static_cast<std::size_t>(lut.size) * lut.size * lut.size;
    if (lut.size == 0) {
        error = "no LUT_3D_SIZE";
        return std::nullopt;
    }
    if (lut.values.size() != expected) {
        error = std::to_string(lut.values.size()) + " values instead of " + std::to_string(expected);
        return std::nullopt;
    }

    return lut;
}

std::span<const std::string_view> ColorLutLoader::extensions() const
{
    return kExtensions;
}

std::string_view ColorLutLoader::kind() const
{
    return ColorLutData::kResourceKind;
}

LoadResult ColorLutLoader::load(const LoadRequest& request) const
{
    std::string error;
    std::optional<ColorLutData> lut = parseCubeLut(request.bytes, error);
    if (!lut) {
        return loadError(std::move(error));
    }
    LoadResult result;
    result.resources.push_back(makeLoadedResource({}, std::move(*lut)));

    return result;
}

} // namespace yqlora
