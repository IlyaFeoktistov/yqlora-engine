#pragma once

#include "yqlora/editor/ui/core/EditorPanel.hpp"

#include "yqlora/editor/BehaviorEditing.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <optional>
#include <string>
#include <vector>

namespace yqlora {
class BehaviorAgent;
} // namespace yqlora

namespace yqlora::editor {

// Панель "Дерево поведения": дерево, выбранное в "Файлах", или дерево
// агента поведения выбранного узла. Слева ключи доски и узлы отступами:
// узлы перетаскивают мышью (на узел, который берёт детей, - ребёнком, на
// другой - перед ним), меню узла добавляет детей по полкам и удаляет. Справа
// поля выбранного узла. В Play у выбранного узла с агентом видно, какая
// ветка выполняется и чем кончился последний шаг каждого узла, и значения
// его доски. Логика - в BehaviorEditing, здесь только рисование и мышь.
class BehaviorTreePanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "BehaviorTree";
    }

    const char* titleKey() const override
    {
        return "editor.window.behaviorTree";
    }

    void draw(EditorContext& context) override;

private:
    // Какое дерево открыть: выбранный файл или дерево агента выбранного узла.
    void follow(EditorContext& context);
    const BehaviorAgent* debuggedAgent(EditorContext& context) const;
    void drawKeys(EditorContext& context, const BehaviorTreeData& tree, const BehaviorAgent* agent);
    void drawNode(
        EditorContext& context,
        const BehaviorTreeData& tree,
        const BehaviorNodeData& node,
        BehaviorPath& path,
        const std::vector<BehaviorNodeState>& states
    );
    void drawNodeMenu(EditorContext& context, const BehaviorTreeData& tree, const BehaviorPath& path);
    // Меню типов по полкам; выбранный тип - в chosen.
    bool drawTypeMenu(EditorContext& context, std::string& chosen);
    void drawFields(EditorContext& context, const BehaviorTreeData& tree);

    ResourceId m_followedResource = 0;
    NodeId m_followedNode = 0;
    // Узел, который тянут мышью; переносится, когда его отпустят на другом.
    std::optional<BehaviorPath> m_dragged;
    std::optional<std::pair<BehaviorPath, BehaviorPath>> m_drop;
    std::string m_newKey;
    // Ключ, чьё имя сейчас правят, и правимое имя.
    std::optional<std::size_t> m_renaming;
    std::string m_rename;
};

} // namespace yqlora::editor
