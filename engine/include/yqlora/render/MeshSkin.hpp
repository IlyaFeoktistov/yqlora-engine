#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/reflection/TypeName.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/scene/Component.hpp"

#include <vector>

namespace yqlora {

// Скин меша рядом с его MeshRenderer: меш гнётся за костями. Кости - узлы
// сцены (обычно узлы той же модели) в порядке костей скелета skin; вершина
// следует за костями из своего потока костей (MeshData::skin) с их весами.
// Без скелета, без потока костей у меша или без костей меш рисуется
// неподвижным, в позе привязки. Модель из файла ставит его сама.
class YQLORA_API MeshSkin final : public Component {
public:
    YQLORA_TYPE(MeshSkin, Component)

    Ref<SkinData> skin;
    std::vector<NodeRef> bones;
};

} // namespace yqlora
