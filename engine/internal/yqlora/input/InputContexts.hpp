#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace yqlora {

class Cursor;
class Input;
class InputContext;
class InputSettings;

// Стек контекстов ввода сцены и его итог: курсор и заглушённые действия.
// У копии сцены для Play свой стек, как и свой курсор.
class YQLORA_API InputContexts {
public:
    // Контекст включился или выключился (InputContext::onEnable, onDisable).
    void add(InputContext& context);
    void remove(const InputContext& context);

    // На стадии ввода, после того как действия посчитаны из сырого ввода:
    // глушит действия групп, которые стек не пускает, и ставит курсор. Стек
    // берётся таким, каким его оставил прошлый кадр.
    //
    // Заглушённая кнопка, которую держат, один раз отпускается; кнопка,
    // вернувшаяся, пока её держат, не зажата до нового нажатия. Ось
    // возвращается сразу. Нажатие и отпускание считаются по итогу прошлого
    // кадра, поэтому ввод, который каждый кадр копируют заново (Play в
    // редакторе), получает их так же.
    void apply(Input& input, Cursor& cursor, const InputSettings& settings);

    bool empty() const;

private:
    struct Entry {
        InputContext* context = nullptr;
        // Контекст мог уйти, не выключившись (сцену разрушили без остановки).
        std::weak_ptr<const void> lifetime;
        std::uint64_t order = 0;
    };

    // Верхний первым.
    std::vector<const Entry*> sorted() const;

    std::vector<Entry> m_entries;
    std::uint64_t m_nextOrder = 0;

    struct ActionMemory {
        // Итог прошлого кадра: от него считаются нажатие и отпускание.
        bool wasDown = false;
        // Кнопку держали, пока она была заглушена: до отпускания не зажата.
        bool awaitingRelease = false;
    };

    std::map<std::string, ActionMemory, std::less<>> m_memory;
};

} // namespace yqlora
