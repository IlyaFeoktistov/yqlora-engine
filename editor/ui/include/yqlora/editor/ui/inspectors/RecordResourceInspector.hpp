#pragma once

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/reflection/Record.hpp"

#include <functional>

namespace yqlora::editor {

// Таблица полей ресурса-записи value. Правку отдаёт в apply; когда ползунок
// отпустили, значение ввели или выбрали, правка закончена и файл пишется.
// Встроенный ресурс только читается.
void drawResourceRecord(
    EditorContext& context,
    ResourceId id,
    const Property& record,
    const RecordValue& value,
    const std::function<void(const RecordValue&)>& apply
);

// Ресурс, который весь - запись T (YQLORA_RECORD): физический материал, слой
// ландшафта. Правка сразу меняет ресурс в кэше (ResourceEditing), и идущая
// сцена видит её со следующего кадра; файл пишется, когда правка закончена.
template <typename T>
class RecordResourceInspector final : public ResourceKindInspector {
public:
    void reset() override
    {
    }

    void draw(EditorContext& context, ResourceId id) override
    {
        ResourceEditing& editing = context.session.resourceEditing();
        const T* data = editing.find<T>(id);
        if (!data) {
            return;
        }
        drawResourceRecord(
            context,
            id,
            recordProperty<T>(),
            PropertyStorage<T>::store(*data),
            [&](const RecordValue& edited) {
                const T value = PropertyStorage<T>::load(edited);
                editing.change<T>(id, [&](T& changed) {
                    changed = value;
                });
            }
        );
    }
};

} // namespace yqlora::editor
