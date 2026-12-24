#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

namespace yqlora::editor {

// Эффект частиц: его поля таблицей свойств, ниже модули - у каждого
// флажок, сворачиваемые поля и удаление, внизу меню "Добавить модуль".
// Правка сразу меняет эффект в кэше (ResourceEditing), идущие эмиттеры
// подхватывают новую ревизию; файл пишется, когда правка закончена.
class ParticleEffectInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;
};

} // namespace yqlora::editor
