#pragma once

#include "yqlora/ai/BehaviorNode.hpp"
#include "yqlora/ai/BehaviorTree.hpp"
#include "yqlora/editor/Command.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

class BehaviorAgent;
class TypeInfo;
class TypeRegistry;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Узел дерева по номерам детей от корня; пустой путь - сам корень.
using BehaviorPath = std::vector<std::size_t>;

// Операции над деревом в файле, без сцены и истории: их зовут команды
// панели "Дерево поведения", и они проверяются тестами отдельно.

// Дерево, с которого начинается новый файл: последовательность с одним
// ожиданием - его сразу видно и оно уже строится.
BehaviorTreeData newBehaviorTree(const TypeRegistry& registry);

BehaviorNodeData* findBehaviorNode(BehaviorTreeData& tree, const BehaviorPath& path);
const BehaviorNodeData* findBehaviorNode(const BehaviorTreeData& tree, const BehaviorPath& path);

// Сколько детей узел может взять ещё: у листа нет, у декоратора один, у
// составного сколько угодно. Узел неизвестного типа детей не берёт.
bool acceptsChild(const TypeRegistry& registry, const BehaviorNodeData& node);

// Ставит node ребёнком parent под номером index (больше числа детей - в
// конец); путь нового узла. nullopt - parent нет или он не берёт детей.
// В пустое дерево узел встаёт корнем (parent пустой).
std::optional<BehaviorPath> insertBehaviorNode(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    const BehaviorPath& parent,
    std::size_t index,
    BehaviorNodeData node
);

// Убирает узел с его веткой; корень убирается целиком.
bool removeBehaviorNode(BehaviorTreeData& tree, const BehaviorPath& path);

// Переносит узел from ребёнком parent под номер index (номер - среди детей
// до переноса). Новый путь; nullopt - перенос в свою же ветку, корень или
// parent не берёт детей.
std::optional<BehaviorPath> moveBehaviorNode(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    const BehaviorPath& from,
    const BehaviorPath& parent,
    std::size_t index
);

// Переименовывает ключ доски и все поля узлов, которые его называют
// (подсказка BlackboardKey). false - ключа нет или имя занято.
bool renameBlackboardKey(
    const TypeRegistry& registry,
    BehaviorTreeData& tree,
    std::string_view from,
    const std::string& to
);

// Типы узлов, которые можно поставить в дерево, в порядке реестра.
std::vector<const TypeInfo*> behaviorNodeTypes(const TypeRegistry& registry);

// Тип узла неизвестен реестру (модуль игры не загружен, тип убран): узел
// показывается как недостающий и хранится как был.
bool behaviorNodeMissing(const TypeRegistry& registry, const BehaviorNodeData& node);

// Состояние узла выполняющегося дерева агента для отладки в Play.
struct BehaviorNodeState {
    BehaviorPath path;
    bool running = false;
    bool ticked = false;
    BehaviorStatus status = BehaviorStatus::Failure;
};

// Состояния всех узлов дерева агента, от корня вглубь; пусто - дерева нет.
std::vector<BehaviorNodeState> behaviorNodeStates(const BehaviorAgent& agent);

// Путь самого глубокого выполняющегося узла агента; nullopt - ничего не идёт.
std::optional<BehaviorPath> runningBehaviorPath(const BehaviorAgent& agent);

// Панель "Дерево поведения" без ImGui: какое дерево открыто и какой узел
// выбран. Правки идут командами в общую историю (отмена и повтор), а в кэш
// ресурсов - сразу; файлы пишет save (Ctrl+S, вместе со сценой).
class BehaviorEditing {
public:
    explicit BehaviorEditing(EditorSession& session)
        : m_session(session)
    {
    }

    void open(ResourceId tree);

    ResourceId tree() const
    {
        return m_tree;
    }

    // Открытое дерево, как его видят все; nullptr - не открыто или не грузится.
    const BehaviorTreeData* data() const;

    const std::optional<BehaviorPath>& selection() const
    {
        return m_selection;
    }

    void select(std::optional<BehaviorPath> path)
    {
        m_selection = std::move(path);
    }

    // Правка дерева командой; mergeable - сливается с прошлой такой же, пока
    // не вызван finishEdit (перетаскивание числа). false - нечего менять
    // или файл не правится.
    bool change(const std::function<void(BehaviorTreeData&)>& edit, bool mergeable = false);

    // Поле field выбранного узла - value; узел пишется в файл заново со
    // всеми полями.
    bool setField(const BehaviorPath& path, std::string_view field, const PropertyValue& value, bool mergeable);

    bool modified() const;
    bool save();
    void clear();

private:
    friend class BehaviorChangeCommand;

    bool replace(ResourceId id, const BehaviorTreeData& data);

    EditorSession& m_session;
    ResourceId m_tree = 0;
    std::optional<BehaviorPath> m_selection;
    // Деревья, как они в файлах: до первой правки и после записи.
    std::map<ResourceId, BehaviorTreeData> m_saved;
};

// Правка дерева: данные до и после целиком (деревья малы).
class BehaviorChangeCommand final : public Command {
public:
    BehaviorChangeCommand(ResourceId tree, BehaviorTreeData before, BehaviorTreeData after, bool mergeable);

    bool apply(EditorSession& session) override;
    void revert(EditorSession& session) override;
    bool merge(const Command& next) override;

    bool changesScene() const override
    {
        return false;
    }

private:
    ResourceId m_tree;
    BehaviorTreeData m_before;
    BehaviorTreeData m_after;
    bool m_mergeable;
};

} // namespace yqlora::editor
