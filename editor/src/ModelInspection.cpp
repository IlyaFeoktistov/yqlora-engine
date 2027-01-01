#include "yqlora/editor/ModelInspection.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ImpostorBaking.hpp"
#include "yqlora/editor/ResourceChoices.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/import/GltfLoader.hpp"
#include "yqlora/import/ModelLods.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

namespace yqlora::editor {

std::optional<ModelInspection> inspectModel(EditorSession& session, ResourceId id)
{
    const auto& project = session.project();
    const auto path = project ? project->resources().path(id) : std::nullopt;
    ResourceCache& cache = session.resources();
    const ModelData* model = path ? cache.find<ModelData>(id) : nullptr;
    if (!model) {
        return std::nullopt;
    }
    ModelInspection inspection;
    inspection.nodes = model->nodes.size();
    const nlohmann::json import = importSettingsOf(session, id);
    inspection.import.scale = import.value(gltf_import::kScaleSetting, gltf_import::kDefaultScale);
    inspection.import.lods = readLodSettings(import);
    inspection.import.impostor = readImpostorSetting(import);
    const nlohmann::json loops = import.value(gltf_import::kAnimationLoopsSetting, nlohmann::json::object());
    const auto& subresources = project->resources().subresources(id);
    for (const std::string& key : model->animations) {
        const auto found = subresources.find(key);
        const AnimationData* data = found != subresources.end() ? cache.find<AnimationData>(found->second) : nullptr;
        const std::string name(subresourceName(key));
        inspection.animations.push_back({
            .id = found != subresources.end() ? found->second : ResourceId{0},
            .name = name,
            .length = data ? data->length : 0.0f,
            .tracks = data ? data->tracks.size() : 0,
        });
        AnimationLoop loop = AnimationLoop::Loop;
        if (const auto setting = loops.find(name); setting != loops.end() && setting->is_string()) {
            loop = enumFromName<AnimationLoop>(setting->get<std::string>()).value_or(loop);
        }
        inspection.import.animationLoops.push_back({name, loop});
    }
    for (const ResourceId mesh : nestedResources(id, *path, cache)) {
        if (const MeshData* data = cache.find<MeshData>(mesh)) {
            MeshSummary summary{
                .id = mesh,
                .label = std::string(subresourceLocalKey(project->resources().key(mesh))),
                .vertices = data->vertices.size(),
                .triangles = data->indices.size() / MeshData::kTriangleCorners,
                .submeshes = data->submeshes.size(),
            };
            for (const MeshLod& lod : data->lods) {
                summary.levelTriangles.push_back(lod.indices.size() / MeshData::kTriangleCorners);
            }
            inspection.meshes.push_back(std::move(summary));
        }
    }

    return inspection;
}

bool applyModelImport(EditorSession& session, ResourceId id, const ModelImport& settings)
{
    nlohmann::json json = importSettingsOf(session, id);
    if (settings.scale == gltf_import::kDefaultScale) {
        json.erase(gltf_import::kScaleSetting);
    } else {
        json[gltf_import::kScaleSetting] = settings.scale;
    }
    // Пишутся только отличные от Loop: Loop - по умолчанию.
    nlohmann::json loops = nlohmann::json::object();
    for (const AnimationLoopSetting& setting : settings.animationLoops) {
        if (setting.loop != AnimationLoop::Loop) {
            loops[setting.name] = enumName(setting.loop);
        }
    }
    if (loops.empty()) {
        json.erase(gltf_import::kAnimationLoopsSetting);
    } else {
        json[gltf_import::kAnimationLoopsSetting] = std::move(loops);
    }

    writeLodSettings(json, settings.lods);
    writeImpostorSetting(json, settings.impostor);
    if (!applyImportSettings(session, id, json)) {
        return false;
    }
    session.impostorBaking().check(id);

    return true;
}

} // namespace yqlora::editor
