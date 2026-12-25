#pragma once

#include "yqlora/animation/Animation.hpp"

#include <cstddef>
#include <string>
#include <vector>

struct cgltf_data;

namespace yqlora {

// Пути узлов файла glTF от корня префаба модели ("Armature/Hips"), по
// индексу узла: так их называют дорожки анимаций. Узел вне сцены файла -
// пустой путь.
std::vector<std::string> gltfNodePaths(const cgltf_data& data);

// Анимация index файла glTF: дорожки Transform3D position (умножено на
// scale), quaternion и scale узлов по путям nodePaths, цикл loop.
// Интерполяция файла: LINEAR - Linear, STEP - Constant, CUBICSPLINE - Free
// с наклонами из файла. Каналы морф-таргетов (weights) пропускаются.
AnimationData readGltfAnimation(
    const cgltf_data& data,
    std::size_t index,
    float scale,
    const std::vector<std::string>& nodePaths,
    AnimationLoop loop
);

} // namespace yqlora
