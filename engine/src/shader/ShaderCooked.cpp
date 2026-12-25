#include "yqlora/shader/ShaderCooked.hpp"

#include "yqlora/resource/CookedFormat.hpp"
#include "yqlora/shader/ShaderData.hpp"

#include <optional>

namespace yqlora {

namespace {

constexpr std::uint32_t kShaderVersion = 2;

template <typename T, typename Write>
void writeList(const std::vector<T>& items, ByteWriter& out, Write write)
{
    out.writeSize(items.size());
    for (const T& item : items) {
        write(item);
    }
}

template <typename T, typename Read>
std::vector<T> readList(ByteReader& in, Read read)
{
    std::vector<T> items(in.readSize());
    for (T& item : items) {
        if (in.failed()) {
            break;
        }
        item = read();
    }

    return items;
}

void writeStrings(const std::vector<std::string>& strings, ByteWriter& out)
{
    writeList(strings, out, [&](const std::string& text) {
        out.writeString(text);
    });
}

std::vector<std::string> readStrings(ByteReader& in)
{
    return readList<std::string>(in, [&] {
        return in.readString();
    });
}

void writeOptional(const std::optional<float>& value, ByteWriter& out)
{
    out.write(value.has_value());
    out.write(value.value_or(0.0f));
}

std::optional<float> readOptional(ByteReader& in)
{
    const bool present = in.read<bool>();
    const auto value = in.read<float>();

    return present ? std::optional(value) : std::nullopt;
}

void writeSlot(const rhi::BindingSlot& slot, ByteWriter& out)
{
    out.write(slot.set);
    out.write(slot.binding);
}

rhi::BindingSlot readSlot(ByteReader& in)
{
    rhi::BindingSlot slot;
    slot.set = in.read<std::uint32_t>();
    slot.binding = in.read<std::uint32_t>();

    return slot;
}

void writeField(const rhi::UniformField& field, ByteWriter& out)
{
    out.writeString(field.name);
    out.write(field.type);
    out.write(field.offset);
    out.write(field.size);
    out.write(field.arraySize);
    out.write(field.arrayStride);
    writeList(field.members, out, [&](const rhi::UniformField& member) {
        writeField(member, out);
    });
}

rhi::UniformField readField(ByteReader& in)
{
    rhi::UniformField field;
    field.name = in.readString();
    field.type = in.read<rhi::ValueType>();
    field.offset = in.read<std::uint32_t>();
    field.size = in.read<std::uint32_t>();
    field.arraySize = in.read<std::uint32_t>();
    field.arrayStride = in.read<std::uint32_t>();
    field.members = readList<rhi::UniformField>(in, [&] {
        return readField(in);
    });

    return field;
}

void writeShaderData(const ShaderData& shader, ByteWriter& out)
{
    writeShaderDesc(shader.desc, out);
    out.write(shader.kind);
    for (const std::optional<rhi::ShaderDesc>* variant :
         {&shader.captureDesc, &shader.depthDesc, &shader.skinnedDesc, &shader.skinnedDepthDesc}) {
        out.write(variant->has_value());
        if (*variant) {
            writeShaderDesc(**variant, out);
        }
    }
    out.write(shader.materialSize);
    writeList(shader.fields, out, [&](const MaterialField& field) {
        out.writeString(field.name);
        out.write(field.type);
        out.write(field.offset);
        out.write(field.size);
        out.write(field.color);
        writeOptional(field.min, out);
        writeOptional(field.max, out);
        writeStrings(field.options, out);
        out.writeArray(std::span<const float>(field.defaultValue));
        out.writeString(field.label);
        out.writeString(field.tooltip);
        out.write(field.hidden);
    });
    writeList(shader.textures, out, [&](const MaterialTexture& texture) {
        out.writeString(texture.name);
        writeSlot(texture.slot, out);
        out.write(texture.dimension);
        out.write(texture.defaultTexture);
        out.writeString(texture.label);
        out.writeString(texture.tooltip);
        out.write(texture.hidden);
    });
}

void readShaderData(ByteReader& in, ShaderData& shader)
{
    shader.desc = readShaderDesc(in);
    shader.kind = in.read<ShaderKind>();
    for (std::optional<rhi::ShaderDesc>* variant :
         {&shader.captureDesc, &shader.depthDesc, &shader.skinnedDesc, &shader.skinnedDepthDesc}) {
        if (in.read<bool>()) {
            *variant = readShaderDesc(in);
        }
    }
    shader.materialSize = in.read<std::uint32_t>();
    shader.fields = readList<MaterialField>(in, [&] {
        MaterialField field;
        field.name = in.readString();
        field.type = in.read<rhi::ValueType>();
        field.offset = in.read<std::uint32_t>();
        field.size = in.read<std::uint32_t>();
        field.color = in.read<bool>();
        field.min = readOptional(in);
        field.max = readOptional(in);
        field.options = readStrings(in);
        field.defaultValue = in.readArray<float>();
        field.label = in.readString();
        field.tooltip = in.readString();
        field.hidden = in.read<bool>();

        return field;
    });
    shader.textures = readList<MaterialTexture>(in, [&] {
        MaterialTexture texture;
        texture.name = in.readString();
        texture.slot = readSlot(in);
        texture.dimension = in.read<rhi::TextureDimension>();
        texture.defaultTexture = in.read<DefaultTexture>();
        texture.label = in.readString();
        texture.tooltip = in.readString();
        texture.hidden = in.read<bool>();

        return texture;
    });
}

} // namespace

void writeShaderDesc(const rhi::ShaderDesc& desc, ByteWriter& out)
{
    out.writeString(desc.name);
    out.writeArray(std::span<const std::uint32_t>(desc.vertex));
    out.writeArray(std::span<const std::uint32_t>(desc.fragment));
    writeList(desc.reflection.bindings, out, [&](const rhi::ShaderBinding& binding) {
        out.writeString(binding.name);
        out.write(binding.kind);
        writeSlot(binding.slot, out);
        out.write(binding.stages);
        out.write(binding.size);
        writeList(binding.fields, out, [&](const rhi::UniformField& field) {
            writeField(field, out);
        });
        out.write(binding.dimension);
    });
    writeList(desc.reflection.vertexInputs, out, [&](const rhi::VertexInput& input) {
        out.writeString(input.name);
        out.write(input.location);
        out.write(input.type);
    });
}

rhi::ShaderDesc readShaderDesc(ByteReader& in)
{
    rhi::ShaderDesc desc;
    desc.name = in.readString();
    desc.vertex = in.readArray<std::uint32_t>();
    desc.fragment = in.readArray<std::uint32_t>();
    desc.reflection.bindings = readList<rhi::ShaderBinding>(in, [&] {
        rhi::ShaderBinding binding;
        binding.name = in.readString();
        binding.kind = in.read<rhi::BindingKind>();
        binding.slot = readSlot(in);
        binding.stages = in.read<rhi::ShaderStages>();
        binding.size = in.read<std::uint32_t>();
        binding.fields = readList<rhi::UniformField>(in, [&] {
            return readField(in);
        });
        binding.dimension = in.read<rhi::TextureDimension>();

        return binding;
    });
    desc.reflection.vertexInputs = readList<rhi::VertexInput>(in, [&] {
        rhi::VertexInput input;
        input.name = in.readString();
        input.location = in.read<std::uint32_t>();
        input.type = in.read<rhi::ValueType>();

        return input;
    });

    return desc;
}

CookedFormat shaderCookedFormat()
{
    return cookedFormat<ShaderData, writeShaderData, readShaderData>(kShaderVersion);
}

} // namespace yqlora
