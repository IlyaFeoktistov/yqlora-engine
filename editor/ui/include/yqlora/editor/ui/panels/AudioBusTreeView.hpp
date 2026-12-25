#pragma once

namespace yqlora::editor {

struct EditorContext;

// Шины раздела Audio деревом (audioBusTree): в строке имя и громкость в
// децибелах, раскрытая шина - все её поля и цепочка эффектов; кнопки
// "Добавить шину" и "Убрать". Каждая правка - одна правка раздела с отменой.
void drawAudioBusTree(EditorContext& context);

} // namespace yqlora::editor
