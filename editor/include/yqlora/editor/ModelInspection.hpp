#pragma once

#include "yqlora/animation/Animation.hpp"
#include "yqlora/import/MeshOptimize.hpp"
#include "yqlora/render/ImpostorData.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace yqlora::editor {

class EditorSession;

struct MeshSummary {
    ResourceId id = 0;
    // Ключ без вида: "Door", "Door#1".
    std::string label;
    std::size_t vertices = 0;
    std::size_t triangles = 0;
    std::size_t submeshes = 0;
    // Треугольников на уровнях детализации после основного.
    std::vector<std::size_t> levelTriangles{};
};

// Анимация файла модели: вложенный ресурс, его имя в файле, длина и число дорожек.
struct AnimationSummary {
    ResourceId id = 0;
    std::string name;
    float length = 0.0f;
    std::size_t tracks = 0;
};

// Цикл анимации модели по её имени в файле (gltf_import::kAnimationLoopsSetting).
struct AnimationLoopSetting {
    std::string name;
    AnimationLoop loop = AnimationLoop::Loop;

    bool operator==(const AnimationLoopSetting&) const = default;
};

// Настройки импорта модели, которые редактор показывает и меняет.
struct ModelImport {
    float scale = 1.0f;
    // По анимации файла, в его порядке.
    std::vector<AnimationLoopSetting> animationLoops{};
    // Уровни детализации мешей (kLodsSetting).
    std::vector<LodSetting> lods = defaultLodSettings();
    // Импостеры мешей (kImpostorSetting); nullopt - их нет.
    std::optional<ImpostorSettings> impostor{};

    bool operator==(const ModelImport&) const = default;
};

// Что инспектор модели показывает: её меши в порядке файла, число узлов и
// настройки импорта, как они записаны в .meta.
struct ModelInspection {
    std::vector<MeshSummary> meshes;
    std::vector<AnimationSummary> animations;
    std::size_t nodes = 0;
    ModelImport import;
};

// nullopt, если id - не файл модели проекта или модель не загрузилась.
std::optional<ModelInspection> inspectModel(EditorSession& session, ResourceId id);

// См. applyImportSettings в ResourceInspection.hpp.
bool applyModelImport(EditorSession& session, ResourceId id, const ModelImport& settings);

} // namespace yqlora::editor
