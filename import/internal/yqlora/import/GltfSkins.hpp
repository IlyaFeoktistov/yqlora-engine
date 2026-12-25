#pragma once

#include "yqlora/render/SkinData.hpp"

#include <cstddef>
#include <string>
#include <vector>

struct cgltf_data;

namespace yqlora {

// Скин index файла glTF: матрицы привязки (без них в файле - единичные) и
// имена костей. Сдвиги матриц умножены на scale, как положения узлов и
// вершин, поэтому меш со скином в масштабе импорта сидит на костях так же.
SkinData readGltfSkin(const cgltf_data& data, std::size_t index, float scale);

// Кости скина index - узлы файла по порядку костей.
std::vector<std::size_t> gltfSkinJoints(const cgltf_data& data, std::size_t index);

} // namespace yqlora
