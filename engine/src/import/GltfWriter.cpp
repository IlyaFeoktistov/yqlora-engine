#include "yqlora/import/GltfWriter.hpp"

#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Utf8Path.hpp"
#include "yqlora/platform/Files.hpp"
#include "yqlora/render/MeshData.hpp"

#include <nlohmann/json.hpp>

#include <cstring>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

namespace yqlora {

namespace {

using Json = nlohmann::json;

// Коды glTF 2.0.
constexpr int kFloatComponent = 5126;
constexpr int kUnsignedIntComponent = 5125;
constexpr int kArrayBuffer = 34962;
constexpr int kElementArrayBuffer = 34963;
// Виды буфера выравниваются по 4 байта, как требует glTF для float.
constexpr std::size_t kAlignment = 4;
constexpr std::string_view kBinaryExtension = ".bin";

class BufferBuilder {
public:
    // Новый вид буфера с байтами bytes; его номер.
    int view(const void* bytes, std::size_t size, int target)
    {
        while (m_bytes.size() % kAlignment != 0) {
            m_bytes.push_back(0);
        }
        const std::size_t offset = m_bytes.size();
        m_bytes.resize(offset + size);
        std::memcpy(m_bytes.data() + offset, bytes, size);
        m_views.push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", size}, {"target", target}});

        return static_cast<int>(m_views.size() - 1);
    }

    const std::vector<char>& bytes() const
    {
        return m_bytes;
    }

    Json views() const
    {
        return m_views;
    }

private:
    std::vector<char> m_bytes;
    Json m_views = Json::array();
};

// Аксессор count элементов type из вида view.
Json accessor(int view, int component, std::size_t count, std::string_view type)
{
    return {{"bufferView", view}, {"componentType", component}, {"count", count}, {"type", type}};
}

} // namespace

bool writeGltf(const std::filesystem::path& file, std::span<const GltfWriteNode> nodes)
{
    BufferBuilder buffer;
    Json accessors = Json::array();
    Json meshes = Json::array();
    Json jsonNodes = Json::array();
    Json materials = Json::array();
    std::map<std::pair<std::string, std::vector<float>>, int> materialIndex;
    const auto materialOf = [&](const GltfWriteMaterial& material) {
        const std::vector<float>
            color{material.baseColor.r, material.baseColor.g, material.baseColor.b, material.baseColor.a};
        const auto key = std::make_pair(material.name, color);
        if (const auto found = materialIndex.find(key); found != materialIndex.end()) {
            return found->second;
        }
        materials.push_back(
            {{"name", material.name}, {"pbrMetallicRoughness", {{"baseColorFactor", color}, {"metallicFactor", 0.0}}}}
        );
        const int index = static_cast<int>(materials.size() - 1);
        materialIndex.emplace(key, index);

        return index;
    };
    const auto add = [&](Json value) {
        accessors.push_back(std::move(value));

        return static_cast<int>(accessors.size() - 1);
    };

    for (const GltfWriteNode& node : nodes) {
        Json jsonNode = {
            {"name", node.name},
            {"translation", {node.position.x, node.position.y, node.position.z}},
            {"rotation", {node.rotation.x, node.rotation.y, node.rotation.z, node.rotation.w}},
            {"scale", {node.scale.x, node.scale.y, node.scale.z}},
        };
        const MeshData* mesh = node.mesh;
        if (mesh && !mesh->vertices.empty()) {
            std::vector<Vec3> positions;
            std::vector<Vec3> normals;
            std::vector<Vec2> uvs;
            std::vector<Vec4> tangents;
            for (const Vertex& vertex : mesh->vertices) {
                positions.push_back(vertex.position);
                normals.push_back(vertex.normal);
                uvs.push_back(vertex.uv0);
                tangents.push_back(vertex.tangent);
            }
            const std::size_t count = positions.size();
            Json position = accessor(
                buffer.view(positions.data(), count * sizeof(Vec3), kArrayBuffer),
                kFloatComponent,
                count,
                "VEC3"
            );
            position["min"] = {mesh->bounds.min.x, mesh->bounds.min.y, mesh->bounds.min.z};
            position["max"] = {mesh->bounds.max.x, mesh->bounds.max.y, mesh->bounds.max.z};
            const Json attributes = {
                {"POSITION", add(position)},
                {"NORMAL",
                 add(accessor(
                     buffer.view(normals.data(), count * sizeof(Vec3), kArrayBuffer),
                     kFloatComponent,
                     count,
                     "VEC3"
                 ))},
                {"TEXCOORD_0",
                 add(accessor(
                     buffer.view(uvs.data(), count * sizeof(Vec2), kArrayBuffer),
                     kFloatComponent,
                     count,
                     "VEC2"
                 ))},
                {"TANGENT",
                 add(accessor(
                     buffer.view(tangents.data(), count * sizeof(Vec4), kArrayBuffer),
                     kFloatComponent,
                     count,
                     "VEC4"
                 ))},
            };
            Json primitives = Json::array();
            for (std::size_t i = 0; i < mesh->submeshes.size(); ++i) {
                const SubMesh& submesh = mesh->submeshes[i];
                const std::uint32_t* first = mesh->indices.data() + submesh.firstIndex;
                Json primitive = {
                    {"attributes", attributes},
                    {"indices",
                     add(accessor(
                         buffer.view(first, submesh.indexCount * sizeof(std::uint32_t), kElementArrayBuffer),
                         kUnsignedIntComponent,
                         submesh.indexCount,
                         "SCALAR"
                     ))},
                };
                if (!node.materials.empty()) {
                    primitive["material"] = materialOf(node.materials[std::min(i, node.materials.size() - 1)]);
                }
                primitives.push_back(std::move(primitive));
            }
            meshes.push_back({{"name", node.name}, {"primitives", std::move(primitives)}});
            jsonNode["mesh"] = static_cast<int>(meshes.size() - 1);
        }
        jsonNodes.push_back(std::move(jsonNode));
    }

    std::filesystem::path binary = file;
    binary.replace_extension(kBinaryExtension);
    const std::vector<char>& bytes = buffer.bytes();
    Json scene = Json::array();
    for (std::size_t i = 0; i < jsonNodes.size(); ++i) {
        scene.push_back(i);
    }
    Json document = {
        {"asset", {{"version", "2.0"}, {"generator", "yqlora"}}},
        {"scene", 0},
        {"scenes", {{{"nodes", scene}}}},
        {"nodes", jsonNodes},
    };
    // Пустых массивов glTF не допускает: их просто нет.
    if (!meshes.empty()) {
        document["meshes"] = meshes;
        document["accessors"] = accessors;
        document["bufferViews"] = buffer.views();
        document["buffers"] = {{{"uri", toUtf8(binary.filename())}, {"byteLength", bytes.size()}}};
    }
    if (!materials.empty()) {
        document["materials"] = materials;
    }

    return platform::writeFileAtomically(binary, std::string_view(bytes.data(), bytes.size()))
           && writeJsonFile(file, document);
}

} // namespace yqlora
