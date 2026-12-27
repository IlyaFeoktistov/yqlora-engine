#pragma once

#include "yqlora/render/PostProcess.hpp"
#include "yqlora/scene/ZoneShape.hpp"

#include <memory>
#include <span>
#include <string_view>

namespace yqlora {
class Node3D;
class Scene;
class TypeRegistry;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;
struct SnapSettings;

// Чьи настройки постобработки правит инспектор.
enum class PostProcessLayerOwner : std::uint8_t {
    Camera,
    Volume,
};

// Эффекты под настройками: под камерой - настройки проекта, под объёмом -
// ещё и главная камера сцены. С них начинается поле, когда его замену
// включают в инспекторе (PostProcessSettings::overrideFrom).
PostProcessEffects postProcessBelow(const Scene& scene, PostProcessLayerOwner owner);

// Типы компонентов-объёмов, которые создаёт "Создать > Объём": постобработка,
// туман, GI.
std::span<const std::string_view> volumeTypes();

// Узел Node3D с именем типа и компонентом объёма typeName (из volumeTypes);
// nullptr, если такого типа нет.
std::unique_ptr<Node3D> makeVolumeNode(const TypeRegistry& registry, std::string_view typeName);

// Объём typeName в сцене там, куда смотрит окно сцены, по правилам
// dropPoint, ребёнком корня одной правкой. nullptr, если не создан.
Node3D* createVolume(EditorSession& session, std::string_view typeName, const SnapSettings& snap);

} // namespace yqlora::editor
