#pragma once

#include "yqlora/math/Math.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Скелет меша со скином из файла модели (вложенный ресурс "skin:Имя"): для
// каждой кости - матрица, которая переводит вершину из пространства меша в
// пространство кости в позе привязки (обратная к мировой матрице кости в
// той позе), и имя кости в файле. Сами кости - узлы префаба модели; их
// ставит MeshSkin::bones в том же порядке.
struct SkinData {
    static constexpr std::string_view kResourceKind = kinds::kSkin;

    std::vector<Mat4> inverseBindMatrices;
    std::vector<std::string> boneNames;

    bool operator==(const SkinData&) const = default;
};

} // namespace yqlora
