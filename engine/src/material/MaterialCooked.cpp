#include "yqlora/material/MaterialData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kMaterialVersion = 1;

void writeMaterial(const MaterialData& material, ByteWriter& out)
{
    out.write(material.shader);
    out.write(material.blend);
    out.write(material.cull);
    out.writeSize(material.values.size());
    for (const auto& [name, values] : material.values) {
        out.writeString(name);
        out.writeArray(std::span<const float>(values));
    }
    out.writeSize(material.textures.size());
    for (const auto& [name, texture] : material.textures) {
        out.writeString(name);
        out.write(texture);
    }
}

void readMaterial(ByteReader& in, MaterialData& material)
{
    material.shader = in.read<ResourceId>();
    material.blend = in.read<MaterialBlend>();
    material.cull = in.read<MaterialCull>();
    const std::size_t values = in.readSize();
    for (std::size_t i = 0; i < values && !in.failed(); ++i) {
        std::string name = in.readString();
        material.values[std::move(name)] = in.readArray<float>();
    }
    const std::size_t textures = in.readSize();
    for (std::size_t i = 0; i < textures && !in.failed(); ++i) {
        std::string name = in.readString();
        material.textures[std::move(name)] = in.read<ResourceId>();
    }
}

} // namespace

CookedFormat materialCookedFormat()
{
    CookedFormat format = cookedFormat<MaterialData, writeMaterial, readMaterial>(kMaterialVersion);
    // Текстуры материала модели - вложенные ресурсы её файла, по имени поля.
    format.link = [](void* data, std::string_view field, ResourceId id) {
        static_cast<MaterialData*>(data)->textures[std::string(field)] = id;
    };

    return format;
}

} // namespace yqlora
