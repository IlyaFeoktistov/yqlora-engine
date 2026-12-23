#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/math/Math.hpp"

#include <filesystem>
#include <span>
#include <string>

namespace yqlora {

struct MeshData;

// Материал записываемой модели: имя и базовый цвет (линейный, с альфой).
struct GltfWriteMaterial {
    std::string name;
    Vec4 baseColor{1.0f};
};

// Узел записываемой модели верхнего уровня: меш в своих осях и положение,
// поворот и масштаб. Подмеш i меша берёт материал materials[i] (последний,
// если подмешей больше).
struct GltfWriteNode {
    std::string name;
    const MeshData* mesh = nullptr;
    Vec3 position{0.0f};
    Quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f};
    std::span<const GltfWriteMaterial> materials;
};

// Пишет модель file (.gltf) и рядом её буфер (то же имя с .bin): положения,
// нормали, UV, касательные и индексы, по мешу на узел. Материал с тем же
// именем и цветом пишется один раз. false - не записалось.
YQLORA_IMPORT_API bool writeGltf(const std::filesystem::path& file, std::span<const GltfWriteNode> nodes);

} // namespace yqlora
