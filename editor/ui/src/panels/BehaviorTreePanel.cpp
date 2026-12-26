#include "yqlora/editor/ui/panels/BehaviorTreePanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/PropertyContext.hpp"
#include "yqlora/editor/ui/widgets/PropertyTable.hpp"

#include "yqlora/ai/BehaviorAgent.hpp"
#include "yqlora/ai/Blackboard.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/scene/Node.hpp"
#include "yqlora/scene/Scene.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <format>
#include <map>

namespace yqlora::editor {

namespace {

constexpr const char* kNodePayload = "YQLORA_BEHAVIOR_NODE";
// Доля ширины панели под дерево; остальное - полям выбранного узла.
constexpr float kTreeShare = 0.55f;

std::string typeLabel(const TypeRegistry& registry, const BehaviorNodeData& node)
{
    const TypeInfo* type = registry.find(node.type);

    return type ? tr(type->nameKey()) : node.type;
}

const char* shapeIcon(const TypeRegistry& registry, const BehaviorNodeData& node)
{
    const auto object = behaviorNodeObject(registry, node);
    if (!object) {
        return icons::kWarning;
    }
    switch (object->shape()) {
    case BehaviorShape::Composite: return icons::kBehaviorComposite;
    case BehaviorShape::Decorator: return icons::kBehaviorDecorator;
    case BehaviorShape::Leaf: break;
    }

    return icons::kBehaviorLeaf;
}

std::string valueText(const PropertyValue& value)
{
    if (const auto* flag = std::get_if<bool>(&value)) {
        return *flag ? "true" : "false";
    }
    if (const auto* number = std::get_if<int>(&value)) {
        return std::to_string(*number);
    }
    if (const auto* number = std::get_if<float>(&value)) {
        return std::format("{:.2f}", *number);
    }
    if (const auto* text = std::get_if<std::string>(&value)) {
        return *text;
    }
    if (const auto* vector = std::get_if<Vec3>(&value)) {
        return std::format("{:.2f} {:.2f} {:.2f}", vector->x, vector->y, vector->z);
    }
    if (const auto* node = std::get_if<NodeRef>(&value)) {
        return node->id != 0 ? std::format("#{}", node->id) : tr("editor.inspector.none");
    }

    return {};
}

// Поле начального значения ключа по его типу; true - значение изменилось.
bool keyValueField(PropertyValue& value)
{
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (auto* flag = std::get_if<bool>(&value)) {
        return ImGui::Checkbox("##value", flag);
    }
    if (auto* number = std::get_if<int>(&value)) {
        return ImGui::DragInt("##value", number);
    }
    if (auto* number = std::get_if<float>(&value)) {
        return ImGui::DragFloat("##value", number, 0.05f);
    }
    if (auto* text = std::get_if<std::string>(&value)) {
        return ImGui::InputText("##value", text);
    }
    if (auto* vector = std::get_if<Vec3>(&value)) {
        return ImGui::DragFloat3("##value", &vector->x, 0.05f);
    }
    // Ссылку на узел ставит игра: восприятие, скрипт.
    ImGui::TextDisabled("%s", tr("editor.behavior.setInGame").c_str());

    return false;
}

} // namespace

void BehaviorTreePanel::follow(EditorContext& context)
{
    EditorSession& session = context.session;
    BehaviorEditing& editing = session.behaviorEditing();
    const ResourceId resource = session.selection().resource();
    if (resource != m_followedResource) {
        m_followedResource = resource;
        if (resource != 0 && session.resources().find<BehaviorTreeData>(resource)) {
            editing.open(resource);
        }
    }
    const NodeId node = session.selection().selected();
    if (node != m_followedNode) {
        m_followedNode = node;
        const Node* selected = session.scene().find(node);
        const auto* agent = selected ? selected->getComponent<BehaviorAgent>() : nullptr;
        if (agent && agent->tree.id != 0) {
            editing.open(agent->tree.id);
        }
    }
}

const BehaviorAgent* BehaviorTreePanel::debuggedAgent(EditorContext& context) const
{
    EditorSession& session = context.session;
    if (!session.playing()) {
        return nullptr;
    }
    const Node* selected = session.scene().find(session.selection().selected());
    const auto* agent = selected ? selected->getComponent<BehaviorAgent>() : nullptr;

    return agent && agent->tree.id == session.behaviorEditing().tree() ? agent : nullptr;
}

void BehaviorTreePanel::draw(EditorContext& context)
{
    if (!beginWindow(context) || !visible()) {
        ImGui::End();

        return;
    }
    follow(context);
    BehaviorEditing& editing = context.session.behaviorEditing();
    const BehaviorTreeData* tree = editing.data();
    if (!tree) {
        ImGui::TextDisabled("%s", tr("editor.behavior.nothingOpen").c_str());
        ImGui::End();

        return;
    }
    // Копия: правка в этом кадре заменяет данные в кэше.
    const BehaviorTreeData shown = *tree;
    const BehaviorAgent* agent = debuggedAgent(context);
    const std::vector<BehaviorNodeState> states = agent ? behaviorNodeStates(*agent) : std::vector<BehaviorNodeState>{};
    if (context.session.playing()) {
        ImGui::TextDisabled("%s", tr(agent ? "editor.behavior.debugging" : "editor.behavior.selectAgent").c_str());
    }

    const float treeWidth = ImGui::GetContentRegionAvail().x * kTreeShare;
    if (ImGui::BeginChild("tree", ImVec2(treeWidth, 0.0f), ImGuiChildFlags_ResizeX)) {
        drawKeys(context, shown, agent);
        ImGui::SeparatorText(tr("editor.behavior.nodes").c_str());
        if (shown.root) {
            BehaviorPath path;
            drawNode(context, shown, *shown.root, path, states);
        } else {
            std::string chosen;
            if (ImGui::Button(tr("editor.behavior.addRoot").c_str())) {
                ImGui::OpenPopup("root");
            }
            if (ImGui::BeginPopup("root")) {
                if (drawTypeMenu(context, chosen)) {
                    const TypeInfo* type = context.registry.find(chosen);
                    const auto object = type ? type->createBehaviorNode() : nullptr;
                    if (object) {
                        const BehaviorNodeData data = behaviorNodeData(context.registry, *object);
                        editing.change([&](BehaviorTreeData& edited) {
                            insertBehaviorNode(context.registry, edited, {}, 0, data);
                        });
                    }
                }
                ImGui::EndPopup();
            }
        }
        // Перенос - после того как дерево нарисовано: пути в нём больше не нужны.
        if (m_drop) {
            const auto [from, target] = *m_drop;
            m_drop.reset();
            const BehaviorNodeData* targetNode = findBehaviorNode(shown, target);
            if (targetNode && from != target) {
                std::optional<BehaviorPath> moved;
                editing.change([&](BehaviorTreeData& edited) {
                    if (acceptsChild(context.registry, *targetNode)) {
                        moved = moveBehaviorNode(context.registry, edited, from, target, targetNode->children.size());
                    } else if (!target.empty()) {
                        const BehaviorPath parent(target.begin(), target.end() - 1);
                        moved = moveBehaviorNode(context.registry, edited, from, parent, target.back());
                    }
                });
                editing.select(moved);
            }
        }
    }
    ImGui::EndChild();
    ImGui::SameLine();
    if (ImGui::BeginChild("fields")) {
        drawFields(context, *editing.data());
    }
    ImGui::EndChild();
    ImGui::End();
}

void BehaviorTreePanel::drawKeys(EditorContext& context, const BehaviorTreeData& tree, const BehaviorAgent* agent)
{
    BehaviorEditing& editing = context.session.behaviorEditing();
    if (!ImGui::CollapsingHeader(tr("editor.behavior.keys").c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
        return;
    }
    constexpr int kColumns = 4;
    if (!tree.keys.empty() && ImGui::BeginTable("keys", kColumns, ImGuiTableFlags_SizingStretchProp)) {
        std::optional<std::size_t> removed;
        for (std::size_t index = 0; index < tree.keys.size(); ++index) {
            const BlackboardKey& key = tree.keys[index];
            ImGui::PushID(static_cast<int>(index));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            // Имя правится целиком и применяется, когда поле отпустили: каждая
            // буква иначе переименовывала бы ключ во всех узлах.
            std::string edited = m_renaming == index ? m_rename : key.name;
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::InputText("##name", &edited)) {
                m_renaming = index;
                m_rename = edited;
            }
            if (ImGui::IsItemDeactivatedAfterEdit() && m_renaming == index) {
                const std::string to = m_rename;
                m_renaming.reset();
                editing.change([&](BehaviorTreeData& changed) {
                    renameBlackboardKey(context.registry, changed, key.name, to);
                });
            }
            ImGui::TableNextColumn();
            const BlackboardKeyType* type = findBlackboardKeyType(propertyTypeOf(key.value));
            ImGui::SetNextItemWidth(-FLT_MIN);
            if (ImGui::BeginCombo("##type", type ? std::string(type->name).c_str() : "?")) {
                for (const BlackboardKeyType& option : blackboardKeyTypes()) {
                    if (ImGui::Selectable(std::string(option.name).c_str(), type == &option)) {
                        editing.change([&](BehaviorTreeData& changed) {
                            changed.keys[index].value = defaultPropertyValue(option.type);
                        });
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::TableNextColumn();
            if (agent) {
                // В Play - значение на доске агента сейчас.
                const auto live = agent->blackboard().get(key.name);
                ImGui::TextUnformatted(live ? valueText(*live).c_str() : "-");
            } else {
                PropertyValue value = key.value;
                if (keyValueField(value)) {
                    editing.change(
                        [&](BehaviorTreeData& changed) {
                            changed.keys[index].value = value;
                        },
                        true
                    );
                }
                if (ImGui::IsItemDeactivatedAfterEdit()) {
                    context.session.finishEdit();
                }
            }
            ImGui::TableNextColumn();
            if (ImGui::SmallButton(icons::kDelete)) {
                removed = index;
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
        if (removed) {
            editing.change([&](BehaviorTreeData& changed) {
                changed.keys.erase(changed.keys.begin() + static_cast<std::ptrdiff_t>(*removed));
            });
        }
    }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * kTreeShare);
    const bool entered = ImGui::InputTextWithHint(
        "##newKey",
        tr("editor.behavior.newKey").c_str(),
        &m_newKey,
        ImGuiInputTextFlags_EnterReturnsTrue
    );
    ImGui::SameLine();
    const bool taken = std::ranges::find(tree.keys, m_newKey, &BlackboardKey::name) != tree.keys.end();
    ImGui::BeginDisabled(m_newKey.empty() || taken);
    if ((ImGui::Button(icons::kAdd) || entered) && !m_newKey.empty() && !taken) {
        const std::string name = m_newKey;
        editing.change([&](BehaviorTreeData& changed) {
            changed.keys.push_back({name, 0.0f});
        });
        m_newKey.clear();
    }
    ImGui::EndDisabled();
}

void BehaviorTreePanel::drawNode(
    EditorContext& context,
    const BehaviorTreeData& tree,
    const BehaviorNodeData& node,
    BehaviorPath& path,
    const std::vector<BehaviorNodeState>& states
)
{
    BehaviorEditing& editing = context.session.behaviorEditing();
    const EditorColors& colors = context.theme.colors();
    const bool missing = behaviorNodeMissing(context.registry, node);
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow
                               | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (node.children.empty()) {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (editing.selection() == path) {
        flags |= ImGuiTreeNodeFlags_Selected;
    }
    const auto state = std::ranges::find(states, path, &BehaviorNodeState::path);
    std::string label = std::format("{}  {}", shapeIcon(context.registry, node), typeLabel(context.registry, node));
    if (missing) {
        label += "  " + tr("editor.behavior.missing");
    }
    bool colored = false;
    if (state != states.end() && state->ticked) {
        const Vec4& color = state->running                             ? colors.behaviorRunning
                            : state->status == BehaviorStatus::Success ? colors.behaviorSuccess
                                                                       : colors.behaviorFailure;
        ImGui::PushStyleColor(ImGuiCol_Text, toImVec4(color));
        colored = true;
    } else if (missing) {
        ImGui::PushStyleColor(ImGuiCol_Text, toImVec4(colors.errorText));
        colored = true;
    }
    ImGui::PushID(static_cast<int>(path.empty() ? 0 : path.back()));
    const bool open = ImGui::TreeNodeEx("##node", flags, "%s", label.c_str());
    if (colored) {
        ImGui::PopStyleColor();
    }
    if (missing) {
        ImGui::SetItemTooltip("%s", trFormat("editor.behavior.missingTooltip", node.type).c_str());
    }
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen()) {
        editing.select(path);
    }
    if (!path.empty() && ImGui::BeginDragDropSource()) {
        m_dragged = path;
        ImGui::SetDragDropPayload(kNodePayload, nullptr, 0);
        ImGui::TextUnformatted(label.c_str());
        ImGui::EndDragDropSource();
    }
    if (ImGui::BeginDragDropTarget()) {
        if (ImGui::AcceptDragDropPayload(kNodePayload) && m_dragged) {
            m_drop = std::pair(*m_dragged, path);
            m_dragged.reset();
        }
        ImGui::EndDragDropTarget();
    }
    if (ImGui::BeginPopupContextItem("menu")) {
        drawNodeMenu(context, tree, path);
        ImGui::EndPopup();
    }
    if (open) {
        for (std::size_t index = 0; index < node.children.size(); ++index) {
            path.push_back(index);
            drawNode(context, tree, node.children[index], path, states);
            path.pop_back();
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void BehaviorTreePanel::drawNodeMenu(EditorContext& context, const BehaviorTreeData& tree, const BehaviorPath& path)
{
    BehaviorEditing& editing = context.session.behaviorEditing();
    const BehaviorNodeData* node = findBehaviorNode(tree, path);
    if (!node) {
        return;
    }
    if (acceptsChild(context.registry, *node) && ImGui::BeginMenu(tr("editor.behavior.addChild").c_str())) {
        std::string chosen;
        if (drawTypeMenu(context, chosen)) {
            const TypeInfo* type = context.registry.find(chosen);
            const auto object = type ? type->createBehaviorNode() : nullptr;
            if (object) {
                const BehaviorNodeData data = behaviorNodeData(context.registry, *object);
                std::optional<BehaviorPath> added;
                editing.change([&](BehaviorTreeData& edited) {
                    added = insertBehaviorNode(context.registry, edited, path, node->children.size(), data);
                });
                editing.select(added);
            }
        }
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem(tr("editor.behavior.delete").c_str())) {
        editing.change([&](BehaviorTreeData& edited) {
            removeBehaviorNode(edited, path);
        });
        editing.select(std::nullopt);
    }
}

bool BehaviorTreePanel::drawTypeMenu(EditorContext& context, std::string& chosen)
{
    // Полки по категориям типов: составные, декораторы, листья и полки игры.
    std::map<std::string, std::vector<const TypeInfo*>> shelves;
    for (const TypeInfo* type : behaviorNodeTypes(context.registry)) {
        shelves[std::string(categoryOf(context.registry, *type))].push_back(type);
    }
    for (auto& [shelf, types] : shelves) {
        const std::string shelfLabel = shelf.empty() ? tr("editor.behavior.other") : tr("category." + shelf);
        if (!ImGui::BeginMenu(shelfLabel.c_str())) {
            continue;
        }
        std::ranges::sort(types, {}, [](const TypeInfo* type) {
            return tr(type->nameKey());
        });
        for (const TypeInfo* type : types) {
            if (ImGui::MenuItem(tr(type->nameKey()).c_str())) {
                chosen = type->name();
            }
            ImGui::SetItemTooltip("%s", tr(type->descriptionKey()).c_str());
        }
        ImGui::EndMenu();
    }

    return !chosen.empty();
}

void BehaviorTreePanel::drawFields(EditorContext& context, const BehaviorTreeData& tree)
{
    BehaviorEditing& editing = context.session.behaviorEditing();
    const auto& selection = editing.selection();
    const BehaviorNodeData* node = selection ? findBehaviorNode(tree, *selection) : nullptr;
    if (!node) {
        ImGui::TextDisabled("%s", tr("editor.behavior.selectNode").c_str());

        return;
    }
    const TypeInfo* type = context.registry.find(node->type);
    auto object = type ? behaviorNodeObject(context.registry, *node) : nullptr;
    if (!object) {
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextColored(
            toImVec4(context.theme.colors().errorText),
            "%s",
            trFormat("editor.behavior.missingTooltip", node->type).c_str()
        );
        ImGui::PopTextWrapPos();

        return;
    }
    ImGui::TextUnformatted(tr(type->nameKey()).c_str());
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", tr(type->descriptionKey()).c_str());
    ImGui::PopTextWrapPos();
    ImGui::Separator();
    std::vector<std::string> keys;
    for (const BlackboardKey& key : tree.keys) {
        keys.push_back(key.name);
    }
    PropertyEditorContext widgets = propertyEditorContext(context);
    widgets.blackboardKeys = keys;
    const BehaviorPath path = *selection;
    bool changedNow = false;
    const bool dragging = drawPropertyTable(
        context.registry,
        widgets,
        *type,
        *object,
        [&](const Property& property, const PropertyValue& value) {
            changedNow = true;
            editing.setField(path, property.name(), value, true);
        }
    );
    context.mouseWrapping = context.mouseWrapping || dragging;
    if (!dragging && !changedNow && !ImGui::IsAnyItemActive()) {
        context.session.finishEdit();
    }
}

} // namespace yqlora::editor
