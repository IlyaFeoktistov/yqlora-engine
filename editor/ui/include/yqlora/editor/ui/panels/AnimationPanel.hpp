#pragma once

#include "yqlora/editor/ui/core/EditorPanel.hpp"
#include "yqlora/editor/ui/widgets/NameDialog.hpp"

#include "yqlora/animation/Animation.hpp"
#include "yqlora/editor/AnimationEditing.hpp"
#include "yqlora/editor/AnimationTimeline.hpp"
#include "yqlora/scene/NodeId.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace yqlora {
class AnimationPlayer;
class Node;
} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Панель "Анимация" внизу редактора: анимации проигрывателя выбранного узла
// (или его предка) на шкале времени. Дорожки свойств с ключами-ромбами и
// строка событий; время тянут по линейке, ключи выделяют щелчком, Ctrl+щелчком
// и рамкой, двигают мышью (с привязкой к шагу, Shift - без неё), удаляют
// Delete, копируют Ctrl+C и вставляют в текущее время Ctrl+V; касательные и
// удаление - в меню ключа. Колесо меняет масштаб шкалы, средняя кнопка
// прокручивает. Логика - в AnimationEditing, здесь только рисование и мышь.
class AnimationPanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "Animation";
    }

    const char* titleKey() const override
    {
        return "editor.window.animation";
    }

    void draw(EditorContext& context) override;

private:
    enum class Drag {
        None,
        Time,
        Length,
        Keys,
        Box,
        Event,
    };

    // Где шкала на экране: левый край дорожек, верх строк, высота строки.
    struct Layout {
        ImVec2 origin{};
        ImVec2 size{};
        float namesWidth = 0.0f;
        float rulerHeight = 0.0f;
        float rowHeight = 0.0f;

        float timelineLeft() const
        {
            return origin.x + namesWidth;
        }

        float rowTop(std::size_t row) const
        {
            return origin.y + rulerHeight + rowHeight * static_cast<float>(row);
        }
    };

    void drawToolbar(EditorContext& context, AnimationPlayer& player, const AnimationData* animation);
    void drawAnimationChoice(EditorContext& context, AnimationPlayer& player);
    void drawTimeline(EditorContext& context, const AnimationData& animation);
    void drawRuler(EditorContext& context, const Layout& layout, const AnimationData& animation);
    void drawRows(EditorContext& context, const Layout& layout, const AnimationData& animation);
    void handleTimelineMouse(EditorContext& context, const Layout& layout, const AnimationData& animation);
    void handleKeyboard(EditorContext& context, const AnimationData& animation);
    void drawKeyMenu(EditorContext& context);
    void drawTrackMenu(EditorContext& context);
    void drawEventMenu(EditorContext& context, const AnimationData& animation);
    // Выбранный узел без проигрывателя: кнопка "Анимировать".
    void drawAnimateOffer(EditorContext& context);
    void openCreateDialog(EditorSession& session, const Node& node);
    void drawCreateDialog(EditorContext& context);

    float snapStep() const;
    // Строка и ключ под точкой экрана; nullopt - ничего.
    std::optional<KeyRef> keyAt(const Layout& layout, const AnimationData& animation, const ImVec2& point) const;
    std::optional<std::size_t> eventAt(const Layout& layout, const AnimationData& animation, const ImVec2& point) const;

    TimelineView m_view;
    // Номера дорожек по строкам панели.
    std::vector<std::size_t> m_rows;
    bool m_snap = true;

    Drag m_drag = Drag::None;
    ImVec2 m_dragStart{};
    float m_dragStartTime = 0.0f;
    // Анимация и ключи на начале перетаскивания: сдвиг считается от них,
    // поэтому привязка не копит ошибку от кадра к кадру.
    std::optional<AnimationData> m_dragOriginal;
    std::vector<KeyRef> m_dragKeys;
    // Номер тянутого события в m_dragOriginal.
    std::size_t m_dragEvent = 0;

    CopiedKeys m_clipboard;
    std::optional<std::size_t> m_selectedEvent;
    std::optional<std::size_t> m_menuTrack;
    float m_menuTime = 0.0f;

    NameDialog m_createDialog;
    // Узел, которому окно создания делает анимацию; 0 - окно закрыто.
    NodeId m_createTarget = 0;
};

} // namespace yqlora::editor
