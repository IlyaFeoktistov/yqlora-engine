#include "yqlora/model/ModelData.hpp"
#include "yqlora/resource/CookedFormat.hpp"

namespace yqlora {

namespace {

constexpr std::uint32_t kModelVersion = 3;
// Узел без меша или без скина.
constexpr std::uint64_t kNoMesh = ~std::uint64_t{0};

void writeIndices(const std::vector<std::size_t>& indices, ByteWriter& out)
{
    out.writeSize(indices.size());
    for (const std::size_t index : indices) {
        out.write(static_cast<std::uint64_t>(index));
    }
}

std::vector<std::size_t> readIndices(ByteReader& in)
{
    std::vector<std::size_t> indices(in.readSize(sizeof(std::uint64_t)));
    for (std::size_t& index : indices) {
        index = static_cast<std::size_t>(in.read<std::uint64_t>());
    }

    return indices;
}

void writeStrings(const std::vector<std::string>& strings, ByteWriter& out)
{
    out.writeSize(strings.size());
    for (const std::string& text : strings) {
        out.writeString(text);
    }
}

std::vector<std::string> readStrings(ByteReader& in)
{
    std::vector<std::string> strings(in.readSize());
    for (std::string& text : strings) {
        text = in.readString();
    }

    return strings;
}

void writeModel(const ModelData& model, ByteWriter& out)
{
    out.writeSize(model.nodes.size());
    for (const ModelNode& node : model.nodes) {
        out.writeString(node.name);
        out.write(node.position);
        out.write(node.rotation);
        out.write(node.scale);
        out.write(node.mesh ? static_cast<std::uint64_t>(*node.mesh) : kNoMesh);
        out.write(node.skin ? static_cast<std::uint64_t>(*node.skin) : kNoMesh);
        writeIndices(node.children, out);
    }
    writeIndices(model.roots, out);
    writeStrings(model.meshes, out);
    writeStrings(model.materials, out);
    out.writeSize(model.skins.size());
    for (const ModelSkin& skin : model.skins) {
        out.writeString(skin.key);
        writeIndices(skin.joints, out);
    }
    writeStrings(model.animations, out);
}

void readModel(ByteReader& in, ModelData& model)
{
    model.nodes.resize(in.readSize());
    for (ModelNode& node : model.nodes) {
        node.name = in.readString();
        node.position = in.read<Vec3>();
        node.rotation = in.read<Quat>();
        node.scale = in.read<Vec3>();
        if (const auto mesh = in.read<std::uint64_t>(); mesh != kNoMesh) {
            node.mesh = static_cast<std::size_t>(mesh);
        }
        if (const auto skin = in.read<std::uint64_t>(); skin != kNoMesh) {
            node.skin = static_cast<std::size_t>(skin);
        }
        node.children = readIndices(in);
    }
    model.roots = readIndices(in);
    model.meshes = readStrings(in);
    model.materials = readStrings(in);
    model.skins.resize(in.readSize());
    for (ModelSkin& skin : model.skins) {
        skin.key = in.readString();
        skin.joints = readIndices(in);
    }
    model.animations = readStrings(in);
}

} // namespace

CookedFormat modelCookedFormat()
{
    return cookedFormat<ModelData, writeModel, readModel>(kModelVersion);
}

} // namespace yqlora
