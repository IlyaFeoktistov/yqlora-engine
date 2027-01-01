#include "yqlora/editor/EditorSettings.hpp"

#include "yqlora/core/JsonFile.hpp"
#include "yqlora/core/Utf8Path.hpp"

#include <nlohmann/json.hpp>

#include <type_traits>

namespace yqlora::editor {

namespace {

constexpr const char* kCameraPreviewKey = "cameraPreview";
constexpr const char* kPlayMutedKey = "playMuted";
constexpr const char* kViewportSkyKey = "viewportSky";
constexpr const char* kViewportPostProcessKey = "viewportPostProcess";
constexpr const char* kViewportShadowCascadesKey = "viewportShadowCascades";
constexpr const char* kViewportAnimateMaterialsKey = "viewportAnimateMaterials";
constexpr const char* kViewportPreviewLightingKey = "viewportPreviewLighting";
constexpr const char* kSceneDebugChannelsKey = "sceneDebugChannels";
constexpr const char* kGameDebugChannelsKey = "gameDebugChannels";
// Разрешение окна игры массивом [ширина, высота].
constexpr const char* kGameResolutionKey = "gameResolution";
constexpr const char* kReparentKeepWorldKey = "reparentKeepWorld";
constexpr const char* kSnapKey = "snap";
constexpr const char* kSnapGridKey = "grid";
constexpr const char* kMoveStepKey = "moveStep";
constexpr const char* kRotateStepKey = "rotateStepDegrees";
constexpr const char* kScaleStepKey = "scaleStep";
constexpr const char* kAlignToSurfaceKey = "alignToSurface";

// Поля привязки с их ключами: одно место и для чтения, и для записи.
template <typename Snap, typename Visitor>
void forEachSnapField(Snap& snap, Visitor&& visit)
{
    visit(kSnapGridKey, snap.grid);
    visit(kMoveStepKey, snap.moveStep);
    visit(kRotateStepKey, snap.rotateStepDegrees);
    visit(kScaleStepKey, snap.scaleStep);
    visit(kAlignToSurfaceKey, snap.alignToSurface);
}
constexpr const char* kCodeEditorKey = "codeEditor";
constexpr const char* kProgramKey = "program";
constexpr const char* kArgumentsKey = "arguments";
constexpr const char* kToolchainKey = "toolchain";
constexpr const char* kRecentTypesKey = "recentTypes";

// Список строк; иначе каналы остаются прежними.
void readChannels(const nlohmann::json& json, const char* key, DebugChannels& channels)
{
    const auto it = json.find(key);
    if (it == json.end() || !it->is_array()) {
        return;
    }
    channels.clear();
    for (const nlohmann::json& channel : *it) {
        if (channel.is_string()) {
            channels.insert(channel.get<std::string>());
        }
    }
}

} // namespace

EditorSettings::EditorSettings(std::filesystem::path file)
    : m_file(std::move(file))
{
}

void EditorSettings::load()
{
    const auto json = readJsonFile(m_file);
    if (!json || !json->is_object()) {
        return;
    }
    if (const auto it = json->find(kCameraPreviewKey); it != json->end() && it->is_boolean()) {
        cameraPreview = it->get<bool>();
    }
    if (const auto it = json->find(kPlayMutedKey); it != json->end() && it->is_boolean()) {
        playMuted = it->get<bool>();
    }
    if (const auto it = json->find(kViewportSkyKey); it != json->end() && it->is_boolean()) {
        viewportSky = it->get<bool>();
    }
    if (const auto it = json->find(kViewportPostProcessKey); it != json->end() && it->is_boolean()) {
        viewportPostProcess = it->get<bool>();
    }
    if (const auto it = json->find(kViewportPreviewLightingKey); it != json->end() && it->is_boolean()) {
        viewportPreviewLighting = it->get<bool>();
    }
    if (const auto it = json->find(kViewportShadowCascadesKey); it != json->end() && it->is_boolean()) {
        viewportShadowCascades = it->get<bool>();
    }
    if (const auto it = json->find(kViewportAnimateMaterialsKey); it != json->end() && it->is_boolean()) {
        viewportAnimateMaterials = it->get<bool>();
    }
    readChannels(*json, kSceneDebugChannelsKey, sceneDebugChannels);
    readChannels(*json, kGameDebugChannelsKey, gameDebugChannels);
    if (const auto it = json->find(kGameResolutionKey);
        it != json->end() && it->is_array() && it->size() == 2 && (*it)[0].is_number() && (*it)[1].is_number()) {
        gameResolution = glm::max(Vec2((*it)[0].get<float>(), (*it)[1].get<float>()), Vec2(0.0f));
    }
    if (const auto it = json->find(kReparentKeepWorldKey); it != json->end() && it->is_boolean()) {
        reparentKeepWorld = it->get<bool>() ? KeepWorld::Yes : KeepWorld::No;
    }
    if (const auto it = json->find(kSnapKey); it != json->end() && it->is_object()) {
        forEachSnapField(snap, [&](const char* key, auto& field) {
            using Field = std::decay_t<decltype(field)>;
            const auto value = it->find(key);
            if (value == it->end()) {
                return;
            }
            if constexpr (std::is_same_v<Field, bool>) {
                if (value->is_boolean()) {
                    field = value->template get<bool>();
                }
            } else if (value->is_number() && value->template get<Field>() > 0) {
                // Шаг 0 или меньше привязку бы сломал: остаётся по умолчанию.
                field = value->template get<Field>();
            }
        });
    }
    if (const auto it = json->find(kToolchainKey); it != json->end() && it->is_object()) {
        for (const ToolchainOverrideField& field : kToolchainOverrideFields) {
            if (const auto value = it->find(field.key); value != it->end() && value->is_string()) {
                toolchain.*field.override = fromUtf8(value->get<std::string>());
            }
        }
    }
    if (const auto it = json->find(kRecentTypesKey); it != json->end() && it->is_object()) {
        for (const auto& [project, types] : it->items()) {
            std::vector<std::string>& list = recentTypes[project];
            for (const nlohmann::json& type : types) {
                if (type.is_string()) {
                    list.push_back(type.get<std::string>());
                }
            }
        }
    }
    if (const auto it = json->find(kCodeEditorKey); it != json->end() && it->is_object()) {
        if (const auto value = it->find(kProgramKey); value != it->end() && value->is_string()) {
            codeEditor.program = fromUtf8(value->get<std::string>());
        }
        if (const auto value = it->find(kArgumentsKey); value != it->end() && value->is_string()) {
            codeEditor.arguments = value->get<std::string>();
        }
    }
}

bool EditorSettings::save() const
{
    nlohmann::json overrides = nlohmann::json::object();
    for (const ToolchainOverrideField& field : kToolchainOverrideFields) {
        if (const std::filesystem::path& path = toolchain.*field.override; !path.empty()) {
            overrides[field.key] = toUtf8(path);
        }
    }

    nlohmann::json snapJson = nlohmann::json::object();
    forEachSnapField(snap, [&](const char* key, const auto& field) {
        snapJson[key] = field;
    });
    nlohmann::json json{
        {kCameraPreviewKey, cameraPreview},
        {kPlayMutedKey, playMuted},
        {kViewportSkyKey, viewportSky},
        {kViewportPostProcessKey, viewportPostProcess},
        {kViewportPreviewLightingKey, viewportPreviewLighting},
        {kViewportShadowCascadesKey, viewportShadowCascades},
        {kViewportAnimateMaterialsKey, viewportAnimateMaterials},
        {kSceneDebugChannelsKey, sceneDebugChannels},
        {kGameDebugChannelsKey, gameDebugChannels},
        {kGameResolutionKey, {gameResolution.x, gameResolution.y}},
        {kSnapKey, snapJson},
        {kToolchainKey, overrides},
        {kRecentTypesKey, recentTypes},
        {kCodeEditorKey,
         {
             {kProgramKey, toUtf8(codeEditor.program)},
             {kArgumentsKey, codeEditor.arguments},
         }},
    };
    if (reparentKeepWorld) {
        json[kReparentKeepWorldKey] = *reparentKeepWorld == KeepWorld::Yes;
    }

    return writeJsonFile(m_file, json);
}

std::vector<std::string>& EditorSettings::recentTypesOf(const std::filesystem::path& project)
{
    return recentTypes[toUtf8(project.lexically_normal())];
}

DebugChannels viewerDebugChannels(const EditorSettings& settings)
{
    DebugChannels channels = settings.sceneDebugChannels;
    channels.insert(settings.gameDebugChannels.begin(), settings.gameDebugChannels.end());

    return channels;
}

} // namespace yqlora::editor
