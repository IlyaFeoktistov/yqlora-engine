#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/Property.hpp"
#include "yqlora/scene/Component.hpp"
#include "yqlora/scene/NodeId.hpp"
#include "yqlora/scene/Prefab.hpp"

#include <cstddef>
#include <vector>

namespace yqlora {

class Node;
class UiScreen;

// Приоритет контекста ввода открытого экрана с needsCursor: выше контекстов
// игры, чтобы меню получало курсор поверх игрока.
inline constexpr int kScreenInputPriority = 100;

// Стек экранов меню на холсте (UiCanvas). push открывает экран поверх
// остальных и ставит фокус в него, pop закрывает верхний и возвращает фокус
// туда, где он был; UiCancel, который не взял элемент в фокусе, закрывает
// верхний экран. Экран - корень ветки элементов с компонентом UiScreen
// (если его нет, он добавляется с пометками по умолчанию).
class YQLORA_API UiScreens final : public Component {
public:
    YQLORA_TYPE(UiScreens, Component)

    // Экран из префаба: создаётся последним ребёнком холста и при закрытии
    // уничтожается. nullptr, если префаб не развернулся.
    Node* push(const Ref<Prefab>& screen);

    // Экран - узел, уже стоящий под холстом: включается, а при закрытии
    // выключается.
    void push(Node& screen);

    // Закрывает верхний экран; false, если стек пуст.
    bool pop();

    // Закрывает все экраны сверху вниз.
    void popAll();

    // Верхний экран; nullptr - стек пуст.
    Node* top() const;

    // Сколько экранов открыто.
    int size() const;

    // Верхний открытый модальный экран; nullptr - такого нет.
    Node* modalTop() const;

protected:
    void onExitScene() override;

private:
    void open(Node& screen, bool instantiated);
    UiScreen* screenOf(NodeId id) const;
    void updatePause();

    std::vector<NodeId> m_stack;
    // Масштаб времени до первого экрана с паузой: его вернёт последний.
    float m_scaleBefore = 1.0f;
    bool m_pausing = false;
};

} // namespace yqlora
