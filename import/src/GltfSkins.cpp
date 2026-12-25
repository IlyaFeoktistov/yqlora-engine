#include "yqlora/import/GltfSkins.hpp"

#include <cgltf.h>
#include <glm/gtc/type_ptr.hpp>

namespace yqlora {

namespace {

constexpr std::size_t kMatrixFloats = 16;
constexpr int kTranslationColumn = 3;

} // namespace

SkinData readGltfSkin(const cgltf_data& data, std::size_t index, float scale)
{
    const cgltf_skin& source = data.skins[index];
    SkinData skin;
    skin.inverseBindMatrices.assign(source.joints_count, Mat4(1.0f));
    if (source.inverse_bind_matrices && source.inverse_bind_matrices->count >= source.joints_count) {
        std::vector<float> values(source.inverse_bind_matrices->count * kMatrixFloats);
        cgltf_accessor_unpack_floats(source.inverse_bind_matrices, values.data(), values.size());
        for (cgltf_size i = 0; i < source.joints_count; ++i) {
            skin.inverseBindMatrices[i] = glm::make_mat4(&values[i * kMatrixFloats]);
        }
    }
    for (Mat4& matrix : skin.inverseBindMatrices) {
        matrix[kTranslationColumn] = Vec4(Vec3(matrix[kTranslationColumn]) * scale, matrix[kTranslationColumn].w);
    }
    for (cgltf_size i = 0; i < source.joints_count; ++i) {
        const char* name = source.joints[i]->name;
        skin.boneNames.emplace_back(name ? name : "");
    }

    return skin;
}

std::vector<std::size_t> gltfSkinJoints(const cgltf_data& data, std::size_t index)
{
    const cgltf_skin& source = data.skins[index];
    std::vector<std::size_t> joints;
    for (cgltf_size i = 0; i < source.joints_count; ++i) {
        joints.push_back(cgltf_node_index(&data, source.joints[i]));
    }

    return joints;
}

} // namespace yqlora
