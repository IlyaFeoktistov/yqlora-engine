#include "yqlora/import/GltfAnimations.hpp"

#include "yqlora/core/Log.hpp"
#include "yqlora/import/GltfNodes.hpp"
#include "yqlora/model/ModelData.hpp"

#include <cgltf.h>

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

constexpr char kPathSeparator = '/';
constexpr std::string_view kTransformComponent = "Transform3D";
constexpr std::string_view kPositionProperty = "position";
constexpr std::string_view kQuaternionProperty = "quaternion";
constexpr std::string_view kScaleProperty = "scale";
// У CUBICSPLINE на ключ три значения: касательная входа, значение, выхода.
constexpr std::size_t kCubicValues = 3;

CurveTangent tangentOf(cgltf_interpolation_type interpolation)
{
    switch (interpolation) {
    case cgltf_interpolation_type_step: return CurveTangent::Constant;
    case cgltf_interpolation_type_cubic_spline: return CurveTangent::Free;
    default: return CurveTangent::Linear;
    }
}

std::string nodeName(const cgltf_node& node)
{
    return node.name ? std::string(node.name) : std::string(kUnnamedModelNode);
}

} // namespace

std::vector<std::string> gltfNodePaths(const cgltf_data& data)
{
    std::vector<std::string> paths(data.nodes_count);
    const std::vector<std::size_t> roots = gltfRoots(data);
    for (cgltf_size i = 0; i < data.nodes_count; ++i) {
        std::vector<const cgltf_node*> chain;
        for (const cgltf_node* node = &data.nodes[i]; node; node = node->parent) {
            chain.push_back(node);
        }
        const auto top = static_cast<std::size_t>(cgltf_node_index(&data, chain.back()));
        if (std::ranges::find(roots, top) == roots.end()) {
            continue;
        }
        std::string path;
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            path += path.empty() ? "" : std::string(1, kPathSeparator);
            path += nodeName(**it);
        }
        paths[i] = std::move(path);
    }

    return paths;
}

AnimationData readGltfAnimation(
    const cgltf_data& data,
    std::size_t index,
    float scale,
    const std::vector<std::string>& nodePaths,
    AnimationLoop loop
)
{
    const cgltf_animation& source = data.animations[index];
    AnimationData animation;
    animation.loop = loop;
    float length = 0.0f;
    bool skippedWeights = false;
    for (cgltf_size c = 0; c < source.channels_count; ++c) {
        const cgltf_animation_channel& channel = source.channels[c];
        if (!channel.target_node || !channel.sampler) {
            continue;
        }
        const auto node = static_cast<std::size_t>(cgltf_node_index(&data, channel.target_node));
        if (node >= nodePaths.size() || nodePaths[node].empty()) {
            continue;
        }
        std::string_view property;
        PropertyType type = PropertyType::Vector3;
        int components = 3;
        switch (channel.target_path) {
        case cgltf_animation_path_type_translation: property = kPositionProperty; break;
        case cgltf_animation_path_type_scale: property = kScaleProperty; break;
        case cgltf_animation_path_type_rotation:
            property = kQuaternionProperty;
            type = PropertyType::Vector4;
            components = 4;
            break;
        default: skippedWeights = true; continue;
        }
        const cgltf_animation_sampler& sampler = *channel.sampler;
        const bool cubic = sampler.interpolation == cgltf_interpolation_type_cubic_spline;
        std::vector<float> times(sampler.input->count);
        cgltf_accessor_unpack_floats(sampler.input, times.data(), times.size());
        const std::size_t perKey = static_cast<std::size_t>(components) * (cubic ? kCubicValues : 1);
        std::vector<float> values(sampler.output->count * cgltf_num_components(sampler.output->type));
        cgltf_accessor_unpack_floats(sampler.output, values.data(), values.size());
        if (values.size() < times.size() * perKey) {
            continue;
        }
        // Положения - в масштабе импорта, как узлы модели.
        const float factor = channel.target_path == cgltf_animation_path_type_translation ? scale : 1.0f;
        const auto read = [&](std::size_t key, std::size_t part) {
            Vec4 value(0.0f);
            for (int i = 0; i < components; ++i) {
                value[i] = values[key * perKey + part * components + static_cast<std::size_t>(i)] * factor;
            }

            return value;
        };
        AnimationTrack track{
            .node = nodePaths[node],
            .component = std::string(kTransformComponent),
            .property = std::string(property),
            .type = type,
        };
        for (std::size_t k = 0; k < times.size(); ++k) {
            AnimationKey key{
                .time = times[k],
                .value = animatedValue(type, read(k, cubic ? 1 : 0)),
                .tangent = tangentOf(sampler.interpolation),
            };
            if (cubic) {
                key.inSlope = read(k, 0);
                key.outSlope = read(k, 2);
            }
            track.keys.push_back(std::move(key));
            length = std::max(length, times[k]);
        }
        animation.tracks.push_back(std::move(track));
    }
    if (skippedWeights) {
        log::warn(
            "glTF animation '{}': morph target channels are skipped",
            source.name ? source.name : std::to_string(index)
        );
    }
    animation.length = length;

    return sanitized(std::move(animation));
}

} // namespace yqlora
