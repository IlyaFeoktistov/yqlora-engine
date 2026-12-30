#include "yqlora/resource/CookedFormat.hpp"

#include "yqlora/render/ImpostorData.hpp"

#include <algorithm>
#include <cassert>

namespace yqlora {

void CookedFormats::add(const CookedFormat& format)
{
    assert(format.write && format.read && "CookedFormats::add: a format writes and reads");
    m_formats[format.kind] = format;
}

const CookedFormat* CookedFormats::find(std::string_view kind) const
{
    const auto found = m_formats.find(kind);

    return found != m_formats.end() ? &found->second : nullptr;
}

bool writeCookedResources(const CookedFormats& formats, std::span<const LoadedResource> resources, ByteWriter& out)
{
    const bool cookable = std::ranges::all_of(resources, [&](const LoadedResource& resource) {
        return formats.find(resource.kind) != nullptr;
    });
    if (!cookable) {
        return false;
    }
    out.writeSize(resources.size());
    for (const LoadedResource& resource : resources) {
        const CookedFormat& format = *formats.find(resource.kind);
        out.writeString(resource.key);
        out.writeString(resource.kind);
        out.write(format.version);
        out.writeSize(resource.links.size());
        for (const NestedLink& link : resource.links) {
            out.writeString(link.key);
            out.writeString(link.field);
        }
        ByteWriter data;
        format.write(resource.data.get(), data);
        out.writeArray(std::span<const std::uint8_t>(data.bytes()));
    }

    return true;
}

std::optional<std::vector<LoadedResource>> readCookedResources(const CookedFormats& formats, ByteReader& in)
{
    std::vector<LoadedResource> resources;
    const std::size_t count = in.readSize();
    for (std::size_t i = 0; i < count && !in.failed(); ++i) {
        LoadedResource resource;
        resource.key = in.readString();
        const std::string kind = in.readString();
        const auto version = in.read<std::uint32_t>();
        const CookedFormat* format = formats.find(kind);
        const std::size_t links = in.readSize();
        for (std::size_t j = 0; j < links && !in.failed(); ++j) {
            std::string linkKey = in.readString();
            resource.links.push_back({std::move(linkKey), in.readString()});
        }
        const auto data = in.readArray<std::uint8_t>();
        if (!format || format->version != version || in.failed()) {
            return std::nullopt;
        }
        ByteReader dataIn(data);
        resource.kind = format->kind;
        resource.data = format->read(dataIn);
        if (!resource.data) {
            return std::nullopt;
        }
        resources.push_back(std::move(resource));
    }
    if (in.failed()) {
        return std::nullopt;
    }

    return resources;
}

void addEngineCookedFormats(CookedFormats& formats)
{
    formats.add(sceneCookedFormat());
    formats.add(prefabCookedFormat());
    formats.add(meshCookedFormat());
    formats.add(skinCookedFormat());
    formats.add(animationCookedFormat());
    formats.add(modelCookedFormat());
    formats.add(materialCookedFormat());
    formats.add(textureCookedFormat());
    formats.add(shaderCookedFormat());
    formats.add(impostorCookedFormat());
    formats.add(impostorSetCookedFormat());
}

} // namespace yqlora
