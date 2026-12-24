#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

namespace yqlora::editor {

// Перевод текстов игры: код языка и список ключей с текстами таблицей
// свойств по полям записи TranslationData. Правка сразу меняет перевод в
// кэше, и идущая игра показывает новые тексты; файл пишется, когда правка
// закончена.
class TranslationInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;
};

} // namespace yqlora::editor
