#pragma once

#include "yqlora/blockout/BlockoutShape.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <optional>
#include <string>
#include <vector>

#include "yqlora/editor/ui/core/EditorPanel.hpp"
#include "yqlora/editor/ui/dialogs/BodyChainDialog.hpp"
#include "yqlora/editor/ui/dialogs/ChainDialog.hpp"
#include "yqlora/editor/ui/dialogs/RopeDialog.hpp"
#include "yqlora/editor/ui/dialogs/TypePickerDialog.hpp"
#include "yqlora/editor/ui/dialogs/VehicleDialog.hpp"
#include "yqlora/editor/ui/widgets/NameDialog.hpp"
#include "yqlora/editor/ui/widgets/ReleaseClick.hpp"

#include "yqlora/scene/Node.hpp"

namespace yqlora::editor {

class Selection;

// Дерево узлов сцены. Выбор здесь и в окне сцены общий: узел, выбранный
// кликом в 3D, подсвечивается в дереве, а его родители раскрываются.
// Отсюда же узлы добавляются и удаляются.
class SceneTreePanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "Scene";
    }

    const char* titleKey() const override
    {
        return "editor.window.scene";
    }

    void draw(EditorContext& context) override;

private:
    void drawNode(const Node& node, Selection& selection, const EditorColors& colors);
    // Пункты меню узла для префабов: сохранить ветку префабом, у корня
    // экземпляра - открыть его префаб и распаковать.
    void drawPrefabItems(const Node& node);
    void handlePrefabAction(EditorContext& context);
    void drawSaveAsPrefabDialog(EditorContext& context);
    void drawSaveAsModelDialog(EditorContext& context);
    // Перенос, отпущенный в этом кадре: сразу по запомненному выбору или
    // через окно с вопросом.
    void handleMove(EditorContext& context);
    void drawKeepWorldDialog(EditorContext& context);

    TypePickerDialog m_addNode;
    ChainDialog m_chain;
    BodyChainDialog m_bodyChain;
    RopeDialog m_rope;
    VehicleDialog m_vehicle;
    // Что было выбрано в прошлом кадре: если выбор сменился не здесь,
    // дерево раскрывается и прокручивается к выбранному узлу.
    NodeId m_lastSelected = 0;
    ReleaseClick m_release;
    bool m_reveal = false;
    // Узел, который просили показать (Pings): путь до него раскрывается,
    // строка прокручивается в вид и подсвечивается.
    NodeId m_pinged = 0;
    double m_pingedAt = 0.0;
    bool m_scrollToPinged = false;
    // Удалять узлы можно только после обхода дерева.
    bool m_deleteRequested = false;
    // Ресурс, отпущенный над узлом (или над пустым местом - 0), тоже ставится
    // в сцену после обхода.
    struct Drop {
        ResourceId resource = 0;
        NodeId parent = 0;
    };
    std::optional<Drop> m_drop;
    // Вид фигуры блокаута, выбранный в меню "Создать": создаётся после окна.
    std::optional<BlockoutKind> m_blockout;
    // Тип объёма из "Создать > Объём": создаётся после окна, как фигура.
    std::optional<std::string> m_volume;
    bool m_decal = false;
    bool m_terrain = false;
    bool m_foliage = false;
    bool m_spline = false;
    std::optional<ResourceId> m_mesh;
    // Узел, отпущенный над другим узлом: перенос к нему. Alt при отпускании
    // один раз делает наоборот запомненному выбору.
    struct Move {
        NodeId node = 0;
        NodeId parent = 0;
        bool invert = false;
    };
    std::optional<Move> m_move;
    // Перенос ждёт ответа в окне "Сохранить положение в мире?".
    std::optional<Move> m_asking;
    bool m_askRequested = false;
    bool m_rememberChoice = false;
    // Действие с префабом из меню узла, после обхода дерева.
    enum class PrefabAction {
        SaveAs,
        Open,
        Unpack,
    };
    struct PrefabRequest {
        PrefabAction action = PrefabAction::SaveAs;
        NodeId node = 0;
    };
    std::optional<PrefabRequest> m_prefabRequest;
    // Ветка, которую сохраняют префабом через окно с именем.
    NodeId m_savingNode = 0;
    NameDialog m_saveAsPrefab;
    // Выбранные узлы, которые сохраняют моделью glTF через окно с именем.
    std::vector<NodeId> m_exporting;
    NameDialog m_saveAsModel;
};

} // namespace yqlora::editor
