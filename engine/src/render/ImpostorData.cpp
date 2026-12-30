#include "yqlora/render/ImpostorData.hpp"

#include <array>
#include <cmath>

namespace yqlora {

namespace {

// 2: порог доли экрана.
constexpr std::uint32_t kImpostorVersion = 2;
constexpr std::array<std::string_view, 1> kExtensions{kImpostorFileExtension};
// 2: ключ содержимого.
constexpr std::uint32_t kImpostorSetVersion = 2;
constexpr std::array<std::string_view, 3> kNestedKinds{kinds::kImpostor, kinds::kMaterial, kinds::kTexture};
// Взгляд ближе к оси Y, чем на такую долю, берёт "вверх" кадра по -Z.
constexpr float kPoleThreshold = 0.999f;
// Камера кадра - на этом числе радиусов от центра: сфера целиком между
// ближней и дальней плоскостью.
constexpr float kEyeDistanceRadii = 2.0f;

float signOf(float value)
{
    return value >= 0.0f ? 1.0f : -1.0f;
}

void writeImpostor(const ImpostorData& data, ByteWriter& out)
{
    out.write(static_cast<std::int32_t>(data.frames));
    out.write(static_cast<std::int32_t>(data.frameSize));
    out.write(data.hemisphere);
    out.write(data.center);
    out.write(data.radius);
    out.write(data.screenSize);
    out.write(data.material);
}

void readImpostor(ByteReader& in, ImpostorData& data)
{
    data.frames = in.read<std::int32_t>();
    data.frameSize = in.read<std::int32_t>();
    data.hemisphere = in.read<bool>();
    data.center = in.read<Vec3>();
    data.radius = in.read<float>();
    data.screenSize = in.read<float>();
    data.material = in.read<ResourceId>();
}

void writeImpostorSet(const ImpostorSetData& data, ByteWriter& out)
{
    out.writeSize(data.meshes.size());
    for (const auto& [mesh, impostor] : data.meshes) {
        out.writeString(mesh);
        out.write(impostor);
    }
    out.write(data.source);
}

void readImpostorSet(ByteReader& in, ImpostorSetData& data)
{
    const std::size_t count = in.readSize();
    for (std::size_t i = 0; i < count && !in.failed(); ++i) {
        std::string mesh = in.readString();
        data.meshes[std::move(mesh)] = in.read<ResourceId>();
    }
    data.source = in.read<std::uint64_t>();
}

} // namespace

std::string impostorKey(std::string_view meshKey)
{
    return std::string(kinds::kImpostor) + ":" + std::string(subresourceLocalKey(meshKey));
}

std::string impostorMaterialKey(std::string_view meshKey)
{
    return std::string(kinds::kMaterial) + ":impostor/" + std::string(subresourceLocalKey(meshKey));
}

std::string impostorAtlasKey(std::string_view meshKey, std::string_view suffix)
{
    return std::string(kinds::kTexture) + ":impostor/" + std::string(subresourceLocalKey(meshKey)) + "/"
           + std::string(suffix);
}

Vec3 impostorDirection(const Vec2& uv, bool hemisphere)
{
    const Vec2 p = uv * 2.0f - 1.0f;
    if (hemisphere) {
        // Ромб |x| + |z| <= 1 верхней полусферы, повёрнутый на весь квадрат.
        const float x = (p.x + p.y) * 0.5f;
        const float z = (p.x - p.y) * 0.5f;

        return glm::normalize(Vec3(x, 1.0f - std::abs(x) - std::abs(z), z));
    }
    Vec2 xz = p;
    const float y = 1.0f - std::abs(p.x) - std::abs(p.y);
    if (y < 0.0f) {
        // Нижняя полусфера - уголки квадрата, сложенные внутрь.
        xz = Vec2((1.0f - std::abs(p.y)) * signOf(p.x), (1.0f - std::abs(p.x)) * signOf(p.y));
    }

    return glm::normalize(Vec3(xz.x, y, xz.y));
}

Vec2 impostorUv(const Vec3& direction, bool hemisphere)
{
    Vec3 d = direction;
    if (hemisphere) {
        d.y = std::max(d.y, 0.0f);
    }
    d /= std::abs(d.x) + std::abs(d.y) + std::abs(d.z);
    if (hemisphere) {
        return Vec2(d.x + d.z, d.x - d.z) * 0.5f + 0.5f;
    }
    Vec2 xz(d.x, d.z);
    if (d.y < 0.0f) {
        xz = Vec2((1.0f - std::abs(d.z)) * signOf(d.x), (1.0f - std::abs(d.x)) * signOf(d.z));
    }

    return xz * 0.5f + 0.5f;
}

Vec3 impostorFrameDirection(int x, int y, int frames, bool hemisphere)
{
    const float last = static_cast<float>(std::max(frames - 1, 1));

    return impostorDirection(Vec2(static_cast<float>(x), static_cast<float>(y)) / last, hemisphere);
}

Mat3 impostorFrameBasis(const Vec3& direction)
{
    const Vec3 up = std::abs(direction.y) < kPoleThreshold ? Vec3(0.0f, 1.0f, 0.0f) : Vec3(0.0f, 0.0f, -1.0f);
    const Vec3 right = glm::normalize(glm::cross(up, direction));

    return Mat3(right, glm::cross(direction, right), direction);
}

Vec3 impostorFrameEye(const Vec3& center, float radius, const Vec3& direction)
{
    return center + direction * radius * kEyeDistanceRadii;
}

Mat4 impostorFrameView(const Vec3& center, float radius, const Vec3& direction)
{
    return glm::lookAtRH(impostorFrameEye(center, radius, direction), center, impostorFrameBasis(direction)[1]);
}

Mat4 impostorFrameProjection(float radius)
{
    // Сфера - между радиусом и тремя радиусами от камеры.
    return glm::orthoRH_ZO(
        -radius,
        radius,
        -radius,
        radius,
        radius * (kEyeDistanceRadii - 1.0f),
        radius * (kEyeDistanceRadii + 1.0f)
    );
}

CookedFormat impostorCookedFormat()
{
    CookedFormat format = cookedFormat<ImpostorData, writeImpostor, readImpostor>(kImpostorVersion);
    format.link = [](void* data, std::string_view field, ResourceId id) {
        if (field == kImpostorMaterialField) {
            static_cast<ImpostorData*>(data)->material = id;
        }
    };

    return format;
}

CookedFormat impostorSetCookedFormat()
{
    CookedFormat format = cookedFormat<ImpostorSetData, writeImpostorSet, readImpostorSet>(kImpostorSetVersion);
    format.link = [](void* data, std::string_view field, ResourceId id) {
        static_cast<ImpostorSetData*>(data)->meshes[std::string(field)] = id;
    };

    return format;
}

std::span<const std::string_view> ImpostorLoader::extensions() const
{
    return kExtensions;
}

std::string_view ImpostorLoader::kind() const
{
    return ImpostorSetData::kResourceKind;
}

std::span<const std::string_view> ImpostorLoader::nestedKinds() const
{
    return kNestedKinds;
}

LoadResult ImpostorLoader::load(const LoadRequest& request) const
{
    ByteReader reader({reinterpret_cast<const std::uint8_t*>(request.bytes.data()), request.bytes.size()});
    std::string magic;
    for (std::size_t i = 0; i < kImpostorFileMagic.size(); ++i) {
        magic.push_back(reader.read<char>());
    }
    if (reader.failed() || magic != kImpostorFileMagic) {
        return loadError("not an impostor file");
    }
    CookedFormats formats;
    addEngineCookedFormats(formats);
    auto resources = readCookedResources(formats, reader);
    if (!resources || !reader.finished()) {
        return loadError("the impostor file is broken or written by another engine version, bake it again");
    }
    LoadResult result;
    result.resources = std::move(*resources);

    return result;
}

} // namespace yqlora
