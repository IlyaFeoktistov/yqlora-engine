#pragma once

#include "yqlora/scene/NodeId.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

namespace yqlora::editor {

class EditorSession;

// "Сохранить как модель": узлы nodes и их потомки с MeshRenderer (фигуры
// блокаута - их мешем из кода) пишутся в folder/name.gltf с буфером .bin,
// по узлу glTF на рендерер в его положении в мире; материалы - с их
// базовым цветом. Файл сразу виден в проекте. Путь записанного файла;
// nullopt, если мешей нет, имя занято или запись не удалась.
std::optional<std::filesystem::path> saveAsModel(
    EditorSession& session,
    std::span<const NodeId> nodes,
    const std::filesystem::path& folder,
    std::string_view name
);

} // namespace yqlora::editor
