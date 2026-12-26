#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/TypeName.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace yqlora {

class Blackboard;
class Node;
class Scene;

// Итог шага узла дерева поведения.
enum class BehaviorStatus : std::uint8_t {
    Success,
    Failure,
    // Ещё делает своё: следующий тик продолжит этот же узел.
    Running,
};

// Сколько детей у узла: у листа нет, у декоратора один, у составного один и больше.
enum class BehaviorShape : std::uint8_t {
    Leaf,
    Decorator,
    Composite,
};

// Что узел видит в тик: узел агента в сцене, его доска, время с прошлого
// тика дерева и сколько дерево уже работает (по нему считают паузы и сроки).
//
// Общее у листьев (агент навигации узла) захватывают и отпускают по имени:
// прерванный лист отпускает (release) - действие выполняется в конце тика
// (finishTick), только если в этом же тике его не захватил (claim) другой
// лист. Ветка, перехватившая управление, ставит агенту новую цель, а
// прерванная ветка ниже его уже не останавливает.
struct YQLORA_API BehaviorContext {
    Node& node;
    Scene& scene;
    Blackboard& blackboard;
    float deltaSeconds = 0.0f;
    double time = 0.0;
    std::vector<std::string> claimed{};
    std::vector<std::pair<std::string, std::function<void()>>> released{};

    void claim(std::string_view resource);
    void release(std::string_view resource, std::function<void()> action);
    // Конец тика дерева: отпускания незахваченного выполняются.
    void finishTick();
};

// Узел дерева поведения во время работы. Тип узла регистрируется как
// компонент: registry.registerBehaviorNode<T>() с полями-свойствами, их
// значения - в файле .ybehavior. Дерево узлов у каждого агента своё, поэтому
// узел хранит своё состояние (какой ребёнок идёт, когда начал) в себе.
// Наследуют не его, а BehaviorLeaf, BehaviorDecorator или BehaviorComposite.
class YQLORA_API BehaviorNode {
public:
    BehaviorNode() = default;
    virtual ~BehaviorNode() = default;

    BehaviorNode(const BehaviorNode&) = delete;
    BehaviorNode& operator=(const BehaviorNode&) = delete;

    // Корень иерархии узлов, как Component у компонентов: typeName чисто
    // виртуальный, поэтому без YQLORA_TYPE. Базы в реестре нет.
    using YqloraThisType = BehaviorNode;
    using YqloraBaseType = void;

    static constexpr std::string_view staticTypeName()
    {
        return "BehaviorNode";
    }

    virtual std::string_view typeName() const = 0;
    virtual BehaviorShape shape() const = 0;

    // Шаг: после покоя сначала onStart, затем tick. Составные узлы и
    // декораторы зовут run своих детей.
    BehaviorStatus run(BehaviorContext& context);
    // Прервать узел, если он выполняется, вместе с выполняющимися детьми:
    // сначала дети, потом onAbort самого узла.
    void abort(BehaviorContext& context);
    // Кадр между тиками: onFrame выполняющихся узлов ветки, сверху вниз.
    // Так действие (поворот) идёт плавно, хотя решения - реже.
    void frame(BehaviorContext& context);

    bool running() const
    {
        return m_running;
    }

    // Итог последнего шага (для отладки дерева).
    BehaviorStatus lastStatus() const
    {
        return m_last;
    }

    // Узел хотя бы раз выполнялся.
    bool ticked() const
    {
        return m_ticked;
    }

    std::span<const std::unique_ptr<BehaviorNode>> children() const
    {
        return m_children;
    }

    // Самый глубокий выполняющийся узел этой ветки; nullptr - ничего не выполняется.
    const BehaviorNode* runningLeaf() const;

protected:
    virtual BehaviorStatus tick(BehaviorContext& context) = 0;

    virtual void onStart(BehaviorContext& /*context*/)
    {
    }

    virtual void onAbort(BehaviorContext& /*context*/)
    {
    }

    // Каждый кадр, пока узел выполняется; deltaSeconds контекста - кадр.
    virtual void onFrame(BehaviorContext& /*context*/)
    {
    }

    BehaviorNode& child(std::size_t index) const
    {
        return *m_children[index];
    }

    std::size_t childCount() const
    {
        return m_children.size();
    }

private:
    // Ставит детей узлам, когда дерево строится из файла.
    friend struct BehaviorTreeBuilder;

    std::vector<std::unique_ptr<BehaviorNode>> m_children;
    bool m_running = false;
    bool m_ticked = false;
    BehaviorStatus m_last = BehaviorStatus::Failure;
};

// Лист: действие или проверка, без детей.
class YQLORA_API BehaviorLeaf : public BehaviorNode {
public:
    YQLORA_TYPE(BehaviorLeaf, BehaviorNode)

    BehaviorShape shape() const final
    {
        return BehaviorShape::Leaf;
    }
};

// Декоратор: меняет итог или ход своего единственного ребёнка.
class YQLORA_API BehaviorDecorator : public BehaviorNode {
public:
    YQLORA_TYPE(BehaviorDecorator, BehaviorNode)

    BehaviorShape shape() const final
    {
        return BehaviorShape::Decorator;
    }
};

// Составной узел: решает, каких детей и в каком порядке выполнять.
class YQLORA_API BehaviorComposite : public BehaviorNode {
public:
    YQLORA_TYPE(BehaviorComposite, BehaviorNode)

    BehaviorShape shape() const final
    {
        return BehaviorShape::Composite;
    }
};

} // namespace yqlora
