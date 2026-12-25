#include "yqlora/editor/ui/panels/AnimationPanel.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/IconButton.hpp"

#include "yqlora/animation/AnimationPlayer.hpp"
#include "yqlora/core/AppPaths.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/editor/ResourceLabel.hpp"
#include "yqlora/editor/SceneEditing.hpp"
#include "yqlora/math/Curve.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/reflection/TypeRegistry.hpp"
#include "yqlora/resource/ResourceCache.hpp"
#include "yqlora/resource/ResourceDatabase.hpp"
#include "yqlora/scene/Node.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <string>

namespace yqlora::editor {

namespace {

// Ширина колонки имён дорожек, доля окна, но не уже и не шире этих точек.
constexpr float kNamesShare = 0.25f;
constexpr float kMinNamesWidth = 140.0f;
constexpr float kMaxNamesWidth = 320.0f;
// Ромб ключа: половина диагонали; за ключ берутся чуть дальше.
constexpr float kKeyRadius = 5.0f;
constexpr float kKeyReach = 7.0f;
// Метка события - флажок этой высоты.
constexpr float kEventSize = 6.0f;
constexpr float kTimeLineWidth = 2.0f;
constexpr float kTickHeight = 6.0f;
// Во сколько раз меняет масштаб шкалы одно деление колеса.
constexpr float kZoomStep = 1.2f;
// Мышь сдвинулась дальше этого (точки) - это тяга, а не щелчок.
constexpr float kDragThreshold = 3.0f;
constexpr float kRowShade = 0.04f;
constexpr float kBoxAlpha = 0.15f;
constexpr float kSnapStepMin = 0.001f;
constexpr float kLengthSpeed = 0.01f;
constexpr const char* kKeyMenu = "AnimationKeyMenu";
constexpr const char* kTrackMenu = "AnimationTrackMenu";
constexpr const char* kEventMenu = "AnimationEventMenu";
constexpr const char* kCurveMenu = "AnimationCurveMenu";
// Кривая рисуется отрезками не длиннее этого, точки.
constexpr float kCurveSegment = 4.0f;
constexpr float kCurveThickness = 1.5f;
constexpr const char* kTimeFormat = "%.2f s";

ImU32 color(const Vec4& value, float alpha = 1.0f)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4(value.r, value.g, value.b, value.a * alpha));
}

bool contains(std::span<const KeyRef> keys, const KeyRef& key)
{
    return std::ranges::find(keys, key) != keys.end();
}

// Подпись дорожки: "Body/Arm  Transform3D.rotation".
std::string trackLabel(const AnimationTrack& track)
{
    const std::string node = track.node.empty() ? std::string(".") : track.node;
    const std::string property = track.component.empty() ? track.property : track.component + "." + track.property;

    return node + "  " + property;
}

} // namespace

void AnimationPanel::draw(EditorContext& context)
{
    // Вкладку спрятали или окно закрыли: предпросмотр возвращает сцене значения.
    if (!beginWindow(context) || !visible()) {
        context.session.animationEditing().stopPreview();
        ImGui::End();

        return;
    }
    EditorSession& session = context.session;
    AnimationEditing& editing = session.animationEditing();
    if (!session.playing()) {
        editing.choosePlayer(session.selectedNode());
    }
    AnimationPlayer* player = editing.player();
    if (session.playing()) {
        ImGui::TextDisabled("%s", tr("editor.animation.playing").c_str());
        ImGui::End();

        return;
    }
    if (!player) {
        drawAnimateOffer(context);
        drawCreateDialog(context);
        ImGui::End();

        return;
    }
    const AnimationData* animation = editing.data();
    drawToolbar(context, *player, animation);
    ImGui::Separator();
    if (animation) {
        drawTimeline(context, *animation);
    } else {
        ImGui::TextDisabled("%s", tr("editor.animation.noAnimation").c_str());
    }
    drawCreateDialog(context);
    ImGui::End();
}

void AnimationPanel::drawAnimateOffer(EditorContext& context)
{
    EditorSession& session = context.session;
    Node* selected = session.selectedNode();
    if (!selected || !session.project()) {
        ImGui::TextDisabled("%s", tr("editor.animation.noPlayer").c_str());

        return;
    }
    ImGui::TextDisabled("%s", trFormat("editor.animation.notAnimated", selected->name()).c_str());
    const std::string label = std::string(icons::kAnimationPlayer) + "  "
                              + trFormat("editor.animation.animate", selected->name());
    if (ImGui::Button(label.c_str())) {
        openCreateDialog(session, *selected);
    }
}

void AnimationPanel::openCreateDialog(EditorSession& session, const Node& node)
{
    const NewResourceType* type = findNewResourceType(AnimationData::kResourceKind);
    if (!type || !session.project()) {
        return;
    }
    ProjectFiles files(*session.project());
    m_createDialog.open(files.suggestName(*type, session.scenePath().parent_path(), node.name()));
    m_createTarget = node.id();
}

void AnimationPanel::drawToolbar(EditorContext& context, AnimationPlayer& player, const AnimationData* animation)
{
    EditorSession& session = context.session;
    AnimationEditing& editing = session.animationEditing();
    const EditorColors& colors = context.theme.colors();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted((std::string(icons::kAnimationPlayer) + "  " + player.owner()->name()).c_str());
    ImGui::SameLine();
    drawAnimationChoice(context, player);
    if (!animation) {
        return;
    }
    ImGui::SameLine();
    if (iconButton(icons::kSkipBack, false)) {
        editing.setTime(0.0f);
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.toStart").c_str());
    ImGui::SameLine();
    const bool playing = editing.previewPlaying();
    if (iconButton(playing ? icons::kPause : icons::kPlay, playing)) {
        if (playing) {
            editing.pausePreview();
        } else {
            editing.playPreview();
        }
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.preview").c_str());
    ImGui::SameLine();
    if (iconButton(icons::kSkipForward, false)) {
        editing.setTime(animation->length);
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.toEnd").c_str());
    ImGui::SameLine();
    ImGui::BeginDisabled(!editing.previewing());
    if (iconButton(icons::kStop, false)) {
        editing.stopPreview();
    }
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("%s", tr("editor.animation.stopPreview").c_str());

    ImGui::SameLine();
    float time = editing.time();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.0f);
    if (ImGui::DragFloat("##time", &time, kLengthSpeed, 0.0f, animation->length, kTimeFormat)) {
        editing.setTime(time);
    }
    ImGui::SameLine();
    ImGui::TextUnformatted("/");
    ImGui::SameLine();
    float length = animation->length;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 5.0f);
    if (ImGui::DragFloat("##length", &length, kLengthSpeed, kMinAnimationLength, 0.0f, kTimeFormat)) {
        editing.change(
            [&](AnimationData& data) {
                data.length = std::max(length, kMinAnimationLength);
            },
            true
        );
    }
    if (ImGui::IsItemDeactivated()) {
        session.finishEdit();
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.length").c_str());

    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 7.0f);
    const std::string_view loopName = enumName(animation->loop);
    if (ImGui::BeginCombo("##loop", trOr("enum." + std::string(loopName), loopName).c_str())) {
        for (std::size_t i = 0; i < std::size(EnumNames<AnimationLoop>::names); ++i) {
            const std::string_view name = EnumNames<AnimationLoop>::names[i];
            if (ImGui::Selectable(trOr("enum." + std::string(name), name).c_str(), loopName == name)) {
                editing.change([&](AnimationData& data) {
                    data.loop = static_cast<AnimationLoop>(i);
                });
                session.finishEdit();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.loop").c_str());

    ImGui::SameLine();
    iconToggle(icons::kSnapGrid, m_snap);
    ImGui::SetItemTooltip("%s", tr("editor.animation.snap").c_str());
    ImGui::SameLine();
    float step = editing.snapStep();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 4.0f);
    ImGui::BeginDisabled(!m_snap);
    if (ImGui::DragFloat("##step", &step, kLengthSpeed, kSnapStepMin, 0.0f, kTimeFormat)) {
        editing.setSnapStep(std::max(step, kSnapStepMin));
    }
    ImGui::EndDisabled();

    ImGui::SameLine();
    const bool recording = editing.recording();
    if (recording) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(color(colors.animationRecord)));
    }
    if (iconButton(icons::kRecord, recording)) {
        editing.setRecording(!recording);
    }
    if (recording) {
        ImGui::PopStyleColor();
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.record").c_str());
    ImGui::SameLine();
    iconToggle(icons::kCurves, m_curves);
    ImGui::SetItemTooltip("%s", tr("editor.animation.curves").c_str());
}

void AnimationPanel::drawAnimationChoice(EditorContext& context, AnimationPlayer& player)
{
    EditorSession& session = context.session;
    AnimationEditing& editing = session.animationEditing();
    const ResourceDatabase* resources = session.project() ? &session.project()->resources() : nullptr;
    const std::string current = editing.animation() != 0 ? resourceLabel({editing.animation()}, resources)
                                                         : tr("editor.animation.choose");
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (!ImGui::BeginCombo("##animation", current.c_str())) {
        return;
    }
    for (const Ref<AnimationData>& animation : player.animations) {
        if (animation.id == 0) {
            continue;
        }
        ImGui::PushID(static_cast<int>(animation.id));
        if (ImGui::Selectable(resourceLabel({animation.id}, resources).c_str(), animation.id == editing.animation())) {
            editing.setAnimation(animation.id);
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::Selectable((std::string(icons::kAdd) + "  " + tr("editor.animation.new")).c_str())) {
        openCreateDialog(session, *player.owner());
    }
    ImGui::EndCombo();
}

void AnimationPanel::drawCreateDialog(EditorContext& context)
{
    EditorSession& session = context.session;
    const NewResourceType* type = findNewResourceType(AnimationData::kResourceKind);
    if (m_createTarget == 0 || !type) {
        return;
    }
    const NameDialog::Text text{
        .title = tr(type->labelKey) + "###NewAnimation",
        .label = tr("editor.files.name"),
        .confirm = tr("editor.files.create"),
        .invalid = tr("editor.files.error.name"),
        .failed = tr("editor.files.error.exists"),
    };
    const auto valid = [&](std::string_view name) {
        return isValidResourceName(*type, name);
    };
    // Новая анимация - рядом со сценой, в список проигрывателя узла и сразу на панель.
    const auto create = [&](const std::string& name) {
        Node* node = session.findNode(m_createTarget);
        if (!node || !session.animationEditing().animate(*node, session.scenePath().parent_path(), name)) {
            return false;
        }
        m_createTarget = 0;

        return true;
    };
    m_createDialog.draw(text, valid, create, context.theme.colors());
}

float AnimationPanel::snapStep() const
{
    return m_snap && !ImGui::GetIO().KeyShift ? kDefaultAnimationSnapStep : 0.0f;
}

void AnimationPanel::drawTimeline(EditorContext& context, const AnimationData& animation)
{
    m_rows.clear();
    for (std::size_t i = 0; i < animation.tracks.size(); ++i) {
        m_rows.push_back(i);
    }
    Layout layout;
    layout.origin = ImGui::GetCursorScreenPos();
    layout.size = ImGui::GetContentRegionAvail();
    layout.namesWidth = std::clamp(layout.size.x * kNamesShare, kMinNamesWidth, kMaxNamesWidth);
    layout.rulerHeight = ImGui::GetFrameHeight();
    layout.rowHeight = ImGui::GetFrameHeight();
    if (m_curves) {
        // Строка полей выбранного ключа кривой под шкалой.
        layout.size.y -= ImGui::GetFrameHeightWithSpacing();
    }
    if (layout.size.x <= layout.namesWidth || layout.size.y <= layout.rulerHeight) {
        return;
    }
    // Поверхность для мыши: пустая кнопка на всю область, по ней видно наведение и фокус.
    ImGui::InvisibleButton(
        "##timeline",
        layout.size,
        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle
    );
    drawRows(context, layout, animation);
    drawRuler(context, layout, animation);
    handleTimelineMouse(context, layout, animation);
    handleKeyboard(context, animation);
    drawKeyMenu(context);
    drawCurveMenu(context);
    drawTrackMenu(context);
    drawEventMenu(context, animation);
    if (m_curves) {
        drawCurveKeyFields(context, animation);
    }
}

void AnimationPanel::drawRuler(EditorContext& context, const Layout& layout, const AnimationData& animation)
{
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const float left = layout.timelineLeft();
    const float right = layout.origin.x + layout.size.x;
    const float top = layout.origin.y;
    const float bottom = top + layout.rulerHeight;
    list.AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), ImGui::GetColorU32(ImGuiCol_FrameBg));
    const float step = m_view.tickStep();
    const ImU32 text = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    for (float time = std::floor(m_view.scroll / step) * step; m_view.timeToX(time) < right - left; time += step) {
        const float x = left + m_view.timeToX(time);
        if (x < left) {
            continue;
        }
        list.AddLine(ImVec2(x, bottom - kTickHeight), ImVec2(x, bottom), text);
        list.AddText(ImVec2(x + 2.0f, top), text, std::format("{:g}", std::round(time * 100.0f) / 100.0f).c_str());
    }
    // Конец анимации: черта, которую тянут.
    const float end = left + m_view.timeToX(animation.length);
    if (end >= left && end <= right) {
        list.AddLine(ImVec2(end, top), ImVec2(end, layout.origin.y + layout.size.y), text, kTimeLineWidth);
    }
    // Текущее время: линия через все строки.
    const float now = left + m_view.timeToX(context.session.animationEditing().time());
    if (now >= left && now <= right) {
        list.AddLine(
            ImVec2(now, top),
            ImVec2(now, layout.origin.y + layout.size.y),
            color(colors.animationTime),
            kTimeLineWidth
        );
    }
}

void AnimationPanel::drawRows(EditorContext& context, const Layout& layout, const AnimationData& animation)
{
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const AnimationEditing& editing = context.session.animationEditing();
    const float left = layout.timelineLeft();
    const float right = layout.origin.x + layout.size.x;
    const ImVec2 clipMin(layout.origin.x, layout.origin.y + layout.rulerHeight);
    const ImVec2 clipMax(right, layout.origin.y + layout.size.y);
    list.PushClipRect(clipMin, clipMax, true);
    const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);
    const ImU32 disabled = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    const float textOffset = (layout.rowHeight - ImGui::GetFontSize()) * math::kHalf;
    for (std::size_t row = 0; row <= m_rows.size(); ++row) {
        const float top = layout.rowTop(row);
        if (row % 2 == 1) {
            list.AddRectFilled(
                ImVec2(layout.origin.x, top),
                ImVec2(right, top + layout.rowHeight),
                color(Vec4(1.0f), kRowShade)
            );
        }
        const float middle = top + layout.rowHeight * math::kHalf;
        if (row == m_rows.size()) {
            // Строка событий: флажки.
            list.AddText(
                ImVec2(layout.origin.x + textOffset, top + textOffset),
                disabled,
                tr("editor.animation.events").c_str()
            );
            for (std::size_t i = 0; i < animation.events.size(); ++i) {
                const float x = left + m_view.timeToX(animation.events[i].time);
                const ImU32 mark = m_selectedEvent == i ? color(colors.selectionOutline) : color(colors.animationKey);
                list.AddLine(ImVec2(x, top + 2.0f), ImVec2(x, top + layout.rowHeight - 2.0f), mark);
                list.AddTriangleFilled(
                    ImVec2(x, top + 2.0f),
                    ImVec2(x + kEventSize, top + 2.0f + kEventSize * math::kHalf),
                    ImVec2(x, top + 2.0f + kEventSize),
                    mark
                );
            }
            continue;
        }
        const AnimationTrack& track = animation.tracks[m_rows[row]];
        const bool known = track.unknownSource.empty();
        list.PushClipRect(ImVec2(layout.origin.x, top), ImVec2(left - 4.0f, top + layout.rowHeight), true);
        list.AddText(
            ImVec2(layout.origin.x + textOffset, top + textOffset),
            known ? textColor : disabled,
            known ? trackLabel(track).c_str() : tr("editor.animation.skippedTrack").c_str()
        );
        list.PopClipRect();
        if (m_curves && m_curveTrack == m_rows[row]) {
            list.AddRectFilled(
                ImVec2(layout.origin.x, top),
                ImVec2(left, top + layout.rowHeight),
                color(colors.animationTime, kBoxAlpha)
            );
        }
        if (m_curves) {
            continue;
        }
        list.PushClipRect(ImVec2(left, top), ImVec2(right, top + layout.rowHeight), true);
        for (std::size_t key = 0; key < track.keys.size(); ++key) {
            const float x = left + m_view.timeToX(track.keys[key].time);
            const bool selected = contains(editing.selection(), KeyRef{m_rows[row], key});
            const ImU32 fill = selected ? color(colors.selectionOutline) : color(colors.animationKey);
            list.AddQuadFilled(
                ImVec2(x, middle - kKeyRadius),
                ImVec2(x + kKeyRadius, middle),
                ImVec2(x, middle + kKeyRadius),
                ImVec2(x - kKeyRadius, middle),
                fill
            );
        }
        list.PopClipRect();
    }
    if (m_curves) {
        drawCurves(context, layout, animation);
    }
    if (m_drag == Drag::Box) {
        const ImVec2 mouse = ImGui::GetMousePos();
        list.AddRectFilled(m_dragStart, mouse, color(colors.selectionOutline, kBoxAlpha));
        list.AddRect(m_dragStart, mouse, color(colors.selectionOutline));
    }
    list.PopClipRect();
}

std::optional<KeyRef> AnimationPanel::keyAt(
    const Layout& layout,
    const AnimationData& animation,
    const ImVec2& point
) const
{
    const float left = layout.timelineLeft();
    for (std::size_t row = 0; row < m_rows.size(); ++row) {
        const float middle = layout.rowTop(row) + layout.rowHeight * math::kHalf;
        if (std::abs(point.y - middle) > kKeyReach) {
            continue;
        }
        const auto& keys = animation.tracks[m_rows[row]].keys;
        for (std::size_t key = keys.size(); key-- > 0;) {
            if (std::abs(left + m_view.timeToX(keys[key].time) - point.x) <= kKeyReach) {
                return KeyRef{m_rows[row], key};
            }
        }
    }

    return std::nullopt;
}

std::optional<std::size_t> AnimationPanel::eventAt(
    const Layout& layout,
    const AnimationData& animation,
    const ImVec2& point
) const
{
    const float top = layout.rowTop(m_rows.size());
    if (point.y < top || point.y > top + layout.rowHeight) {
        return std::nullopt;
    }
    for (std::size_t i = animation.events.size(); i-- > 0;) {
        if (std::abs(layout.timelineLeft() + m_view.timeToX(animation.events[i].time) - point.x) <= kKeyReach) {
            return i;
        }
    }

    return std::nullopt;
}

void AnimationPanel::handleTimelineMouse(EditorContext& context, const Layout& layout, const AnimationData& animation)
{
    EditorSession& session = context.session;
    AnimationEditing& editing = session.animationEditing();
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 mouse = io.MousePos;
    const bool hovered = ImGui::IsItemHovered();
    const float left = layout.timelineLeft();
    const float mouseTime = m_view.xToTime(mouse.x - left);
    const bool inTimeline = mouse.x >= left;
    const bool onRuler = mouse.y < layout.origin.y + layout.rulerHeight;

    if (hovered && io.MouseWheel != 0.0f && inTimeline) {
        if (io.KeyShift) {
            m_view.scrollBy(-io.MouseWheel * m_view.pixelsPerSecond * m_view.tickStep());
        } else {
            m_view.zoomAt(mouse.x - left, std::pow(kZoomStep, io.MouseWheel));
        }
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f)) {
        m_view.scrollBy(-io.MouseDelta.x);
    }

    if (hovered && inTimeline && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        m_dragStart = mouse;
        m_dragStartTime = mouseTime;
        const float end = left + m_view.timeToX(animation.length);
        if (onRuler && std::abs(mouse.x - end) <= kKeyReach) {
            m_drag = Drag::Length;
        } else if (onRuler) {
            m_drag = Drag::Time;
        } else if (m_curves) {
            handleCurveClick(context, layout, animation);
        } else if (const auto key = keyAt(layout, animation, mouse)) {
            std::vector<KeyRef> selection(editing.selection().begin(), editing.selection().end());
            if (io.KeyCtrl) {
                const auto found = std::ranges::find(selection, *key);
                if (found != selection.end()) {
                    selection.erase(found);
                } else {
                    selection.push_back(*key);
                }
            } else if (!contains(selection, *key)) {
                selection = {*key};
            }
            editing.select(selection);
            m_selectedEvent.reset();
            m_drag = Drag::Keys;
            m_dragOriginal = animation;
            m_dragKeys = selection;
        } else if (const auto event = eventAt(layout, animation, mouse)) {
            m_selectedEvent = event;
            editing.select({});
            m_drag = Drag::Event;
            m_dragOriginal = animation;
            m_dragEvent = *event;
        } else {
            m_drag = Drag::Box;
            m_selectedEvent.reset();
        }
    }
    const bool dragged = std::abs(mouse.x - m_dragStart.x) > kDragThreshold
                         || std::abs(mouse.y - m_dragStart.y) > kDragThreshold;
    switch (m_drag) {
    case Drag::Time: editing.setTime(snapTime(std::max(mouseTime, 0.0f), snapStep())); break;
    case Drag::Length:
        editing.change(
            [&](AnimationData& data) {
                data.length = std::max(snapTime(mouseTime, snapStep()), kMinAnimationLength);
            },
            true
        );
        break;
    case Drag::Keys:
        if (dragged && m_dragOriginal) {
            std::vector<KeyRef> moved;
            editing.change(
                [&](AnimationData& data) {
                    data = *m_dragOriginal;
                    moved = moveKeys(data, m_dragKeys, mouseTime - m_dragStartTime, snapStep());
                },
                true
            );
            editing.select(moved);
        }
        break;
    case Drag::Event:
        if (dragged && m_dragOriginal && m_dragEvent < m_dragOriginal->events.size()) {
            AnimationEvent moved = m_dragOriginal->events[m_dragEvent];
            moved.time = std::max(0.0f, snapTime(moved.time + mouseTime - m_dragStartTime, snapStep()));
            editing.change(
                [&](AnimationData& data) {
                    data = *m_dragOriginal;
                    data.events[m_dragEvent] = moved;
                },
                true
            );
            // События идут по времени: сдвинутое могло встать на другое место.
            if (const AnimationData* changed = editing.data()) {
                const auto found = std::ranges::find(changed->events, moved);
                if (found != changed->events.end()) {
                    m_selectedEvent = static_cast<std::size_t>(found - changed->events.begin());
                }
            }
        }
        break;
    case Drag::CurveKey:
        if (dragged) {
            dragCurveKey(context, layout, mouseTime);
        }
        break;
    case Drag::Box:
    case Drag::None: break;
    }
    if (m_drag != Drag::None && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        if (m_drag == Drag::Box) {
            const auto rowOf = [&](float y) {
                const float offset = (y - layout.origin.y - layout.rulerHeight) / layout.rowHeight;

                return static_cast<std::size_t>(std::max(offset, 0.0f));
            };
            if (dragged) {
                editing.select(keysInBox(
                    animation,
                    m_rows,
                    rowOf(m_dragStart.y),
                    rowOf(mouse.y),
                    m_view.xToTime(m_dragStart.x - left),
                    mouseTime
                ));
            } else {
                editing.select({});
            }
        }
        // Правка мышью кончилась: следующая - отдельный шаг истории.
        session.finishEdit();
        m_drag = Drag::None;
        m_dragOriginal.reset();
    }

    // В виде кривых имя дорожки выбирает её кривые.
    if (m_curves && hovered && !inTimeline && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const float offset = (mouse.y - layout.origin.y - layout.rulerHeight) / layout.rowHeight;
        if (offset >= 0.0f && static_cast<std::size_t>(offset) < m_rows.size()) {
            m_curveTrack = m_rows[static_cast<std::size_t>(offset)];
            m_curveKey.reset();
        }
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
        m_menuTime = std::max(snapTime(mouseTime, snapStep()), 0.0f);
        if (!inTimeline) {
            const float offset = (mouse.y - layout.origin.y - layout.rulerHeight) / layout.rowHeight;
            const auto row = offset >= 0.0f ? static_cast<std::size_t>(offset) : m_rows.size() + 1;
            if (row < m_rows.size()) {
                m_menuTrack = m_rows[row];
                ImGui::OpenPopup(kTrackMenu);
            }
        } else if (m_curves) {
            if (handleCurveClick(context, layout, animation) && m_curveKey) {
                m_drag = Drag::None;
                ImGui::OpenPopup(kCurveMenu);
            }
        } else if (const auto key = keyAt(layout, animation, mouse)) {
            if (!contains(editing.selection(), *key)) {
                editing.select({*key});
            }
            ImGui::OpenPopup(kKeyMenu);
        } else if (const auto event = eventAt(layout, animation, mouse)) {
            m_selectedEvent = event;
            ImGui::OpenPopup(kEventMenu);
        } else if (mouse.y >= layout.rowTop(m_rows.size())) {
            m_selectedEvent.reset();
            ImGui::OpenPopup(kEventMenu);
        }
    }
}

const AnimationTrack* AnimationPanel::curveTrack(const AnimationData& animation) const
{
    if (!m_curves || !m_curveTrack || *m_curveTrack >= animation.tracks.size()) {
        return nullptr;
    }
    const AnimationTrack& track = animation.tracks[*m_curveTrack];

    return track.unknownSource.empty() && isInterpolated(track.type) ? &track : nullptr;
}

CurveView AnimationPanel::curveView(const Layout& layout, const AnimationTrack& track) const
{
    return fitTrackView(track, m_view.xToTime(0.0f), m_view.xToTime(layout.size.x - layout.namesWidth));
}

ImVec2 AnimationPanel::curvePoint(const Layout& layout, const CurveView& view, float time, float value) const
{
    const float top = layout.origin.y + layout.rulerHeight;
    const float height = layout.size.y - layout.rulerHeight;
    const float share = (value - view.valueMin) / (view.valueMax - view.valueMin);

    return {layout.timelineLeft() + m_view.timeToX(time), top + (1.0f - share) * height};
}

float AnimationPanel::curveValueAt(const Layout& layout, const CurveView& view, float y) const
{
    const float top = layout.origin.y + layout.rulerHeight;
    const float height = layout.size.y - layout.rulerHeight;

    return view.valueMin + (1.0f - (y - top) / height) * (view.valueMax - view.valueMin);
}

void AnimationPanel::drawCurves(EditorContext& context, const Layout& layout, const AnimationData& animation)
{
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    const float left = layout.timelineLeft();
    const float right = layout.origin.x + layout.size.x;
    const float top = layout.origin.y + layout.rulerHeight;
    const float bottom = layout.origin.y + layout.size.y;
    list.AddRectFilled(ImVec2(left, top), ImVec2(right, bottom), ImGui::GetColorU32(ImGuiCol_FrameBg));
    const AnimationTrack* track = curveTrack(animation);
    if (!track) {
        list.AddText(
            ImVec2(left + ImGui::GetStyle().FramePadding.x, top + ImGui::GetStyle().FramePadding.y),
            ImGui::GetColorU32(ImGuiCol_TextDisabled),
            tr("editor.animation.chooseCurve").c_str()
        );

        return;
    }
    const CurveView view = curveView(layout, *track);
    if (view.valueMin < 0.0f && view.valueMax > 0.0f) {
        const float zero = curvePoint(layout, view, 0.0f, 0.0f).y;
        list.AddLine(ImVec2(left, zero), ImVec2(right, zero), ImGui::GetColorU32(ImGuiCol_Border));
    }
    const std::array<Vec4, 4> axes{colors.axisX, colors.axisY, colors.axisZ, colors.axisW};
    const int components = interpolatedComponents(track->type);
    const float radius = kKeyRadius;
    for (int c = 0; c < components; ++c) {
        const Curve curve = componentCurve(*track, c);
        const ImU32 lineColor = color(components == 1 ? colors.animationKey : axes[static_cast<std::size_t>(c)]);
        ImVec2 previous = curvePoint(layout, view, m_view.xToTime(0.0f), evaluate(curve, m_view.xToTime(0.0f)));
        for (float x = kCurveSegment; x <= right - left; x += kCurveSegment) {
            const float time = m_view.xToTime(x);
            const ImVec2 point = curvePoint(layout, view, time, evaluate(curve, time));
            list.AddLine(previous, point, lineColor, kCurveThickness);
            previous = point;
        }
        for (std::size_t key = 0; key < curve.keys.size(); ++key) {
            const ImVec2 point = curvePoint(layout, view, curve.keys[key].time, curve.keys[key].value);
            const bool chosen = m_curveKey == key && m_curveComponent == c;
            list.AddCircleFilled(point, radius, chosen ? color(colors.selectionOutline) : lineColor);
        }
    }
}

bool AnimationPanel::handleCurveClick(EditorContext& context, const Layout& layout, const AnimationData& animation)
{
    const AnimationTrack* track = curveTrack(animation);
    if (!track) {
        return false;
    }
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const CurveView view = curveView(layout, *track);
    const int components = interpolatedComponents(track->type);
    for (int c = 0; c < components; ++c) {
        const Curve curve = componentCurve(*track, c);
        for (std::size_t key = 0; key < curve.keys.size(); ++key) {
            const ImVec2 point = curvePoint(layout, view, curve.keys[key].time, curve.keys[key].value);
            if (std::abs(point.x - mouse.x) <= kKeyReach && std::abs(point.y - mouse.y) <= kKeyReach) {
                m_curveKey = key;
                m_curveKeyStart = key;
                m_curveComponent = c;
                m_drag = Drag::CurveKey;
                m_dragOriginal = animation;

                return true;
            }
        }
    }
    m_curveKey.reset();
    if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        return false;
    }
    // Новый ключ на кривой, ближайшей к курсору по высоте.
    const float time = std::max(snapTime(m_view.xToTime(mouse.x - layout.timelineLeft()), snapStep()), 0.0f);
    int nearest = 0;
    float distance = std::numeric_limits<float>::max();
    for (int c = 0; c < components; ++c) {
        const float y = curvePoint(layout, view, time, evaluate(componentCurve(*track, c), time)).y;
        if (std::abs(y - mouse.y) < distance) {
            distance = std::abs(y - mouse.y);
            nearest = c;
        }
    }
    const float value = curveValueAt(layout, view, mouse.y);
    const std::size_t trackIndex = *m_curveTrack;
    std::size_t added = 0;
    context.session.animationEditing().change([&](AnimationData& data) {
        added = addTrackKey(data.tracks[trackIndex], nearest, time, value);
    });
    context.session.finishEdit();
    m_curveKey = added;
    m_curveComponent = nearest;

    return true;
}

void AnimationPanel::dragCurveKey(EditorContext& context, const Layout& layout, float mouseTime)
{
    if (!m_dragOriginal || !m_curveTrack || !m_curveKey) {
        return;
    }
    const AnimationTrack& original = m_dragOriginal->tracks.at(*m_curveTrack);
    const CurveView view = curveView(layout, original);
    const float value = curveValueAt(layout, view, ImGui::GetIO().MousePos.y);
    const float startTime = original.keys.at(m_curveKeyStart).time;
    const float time = std::max(snapTime(startTime + mouseTime - m_dragStartTime, snapStep()), 0.0f);
    const std::size_t trackIndex = *m_curveTrack;
    std::size_t moved = 0;
    context.session.animationEditing().change(
        [&](AnimationData& data) {
            data = *m_dragOriginal;
            moved = moveTrackKey(data.tracks[trackIndex], m_curveKeyStart, m_curveComponent, time, value);
        },
        true
    );
    m_curveKey = moved;
}

void AnimationPanel::drawCurveMenu(EditorContext& context)
{
    if (!ImGui::BeginPopup(kCurveMenu)) {
        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    const std::optional<std::size_t> track = m_curveTrack;
    const std::optional<std::size_t> key = m_curveKey;
    if (track && key) {
        ImGui::TextDisabled("%s", tr("editor.animation.tangent").c_str());
        for (std::size_t i = 0; i < std::size(EnumNames<CurveTangent>::names); ++i) {
            const std::string_view name = EnumNames<CurveTangent>::names[i];
            if (ImGui::MenuItem(trOr("enum." + std::string(name), name).c_str())) {
                editing.change([&](AnimationData& data) {
                    setTrackKeyTangent(data.tracks.at(*track), *key, static_cast<CurveTangent>(i));
                });
                context.session.finishEdit();
            }
        }
        ImGui::Separator();
        if (ImGui::MenuItem(tr("editor.animation.deleteKeys").c_str())) {
            const std::vector<KeyRef> keys{{*track, *key}};
            editing.change([&](AnimationData& data) {
                deleteKeys(data, keys);
            });
            m_curveKey.reset();
            context.session.finishEdit();
        }
    }
    ImGui::EndPopup();
}

void AnimationPanel::drawCurveKeyFields(EditorContext& context, const AnimationData& animation)
{
    const AnimationTrack* track = curveTrack(animation);
    if (!track || !m_curveKey || *m_curveKey >= track->keys.size()) {
        ImGui::TextDisabled("%s", tr("editor.animation.curveHelp").c_str());

        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    const AnimationKey& key = track->keys[*m_curveKey];
    const auto c = static_cast<glm::length_t>(m_curveComponent);
    const std::size_t trackIndex = *m_curveTrack;
    const std::size_t keyIndex = *m_curveKey;
    float point[2] = {key.time, animatedComponents(key.value)[c]};
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::DragFloat2("##curveKey", point, kLengthSpeed)) {
        std::size_t moved = keyIndex;
        editing.change(
            [&](AnimationData& data) {
                moved = moveTrackKey(data.tracks[trackIndex], keyIndex, m_curveComponent, point[0], point[1]);
            },
            true
        );
        m_curveKey = moved;
    }
    if (ImGui::IsItemDeactivated()) {
        context.session.finishEdit();
    }
    if (key.tangent != CurveTangent::Free) {
        return;
    }
    ImGui::SameLine();
    float slopes[2] = {key.inSlope[c], key.outSlope[c]};
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::DragFloat2("##curveSlopes", slopes, kLengthSpeed)) {
        editing.change(
            [&](AnimationData& data) {
                AnimationKey& changed = data.tracks[trackIndex].keys[keyIndex];
                changed.inSlope[c] = slopes[0];
                changed.outSlope[c] = slopes[1];
            },
            true
        );
    }
    ImGui::SetItemTooltip("%s", tr("editor.animation.slopes").c_str());
    if (ImGui::IsItemDeactivated()) {
        context.session.finishEdit();
    }
}

void AnimationPanel::handleKeyboard(EditorContext& context, const AnimationData& animation)
{
    if (!ImGui::IsWindowFocused() || ImGui::GetIO().WantTextInput) {
        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
        const std::vector<KeyRef> selection(editing.selection().begin(), editing.selection().end());
        if (!selection.empty()) {
            editing.change([&](AnimationData& data) {
                deleteKeys(data, selection);
            });
            editing.select({});
        } else if (m_selectedEvent && *m_selectedEvent < animation.events.size()) {
            const std::size_t event = *m_selectedEvent;
            editing.change([&](AnimationData& data) {
                data.events.erase(data.events.begin() + static_cast<std::ptrdiff_t>(event));
            });
            m_selectedEvent.reset();
        }
        context.session.finishEdit();
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C, false) && !editing.selection().empty()) {
        m_clipboard = copyKeys(animation, editing.selection());
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V, false) && !m_clipboard.keys.empty()) {
        std::vector<KeyRef> pasted;
        editing.change([&](AnimationData& data) {
            pasted = pasteKeys(data, m_clipboard, editing.time());
        });
        editing.select(pasted);
        context.session.finishEdit();
    }
}

void AnimationPanel::drawKeyMenu(EditorContext& context)
{
    if (!ImGui::BeginPopup(kKeyMenu)) {
        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    const std::vector<KeyRef> selection(editing.selection().begin(), editing.selection().end());
    ImGui::TextDisabled("%s", tr("editor.animation.tangent").c_str());
    for (std::size_t i = 0; i < std::size(EnumNames<CurveTangent>::names); ++i) {
        const std::string_view name = EnumNames<CurveTangent>::names[i];
        if (ImGui::MenuItem(trOr("enum." + std::string(name), name).c_str())) {
            editing.change([&](AnimationData& data) {
                setTangent(data, selection, static_cast<CurveTangent>(i));
            });
            context.session.finishEdit();
        }
    }
    ImGui::Separator();
    if (ImGui::MenuItem(tr("editor.animation.copyKeys").c_str(), "Ctrl+C")) {
        if (const AnimationData* data = editing.data()) {
            m_clipboard = copyKeys(*data, selection);
        }
    }
    if (ImGui::MenuItem(tr("editor.animation.deleteKeys").c_str(), "Delete")) {
        editing.change([&](AnimationData& data) {
            deleteKeys(data, selection);
        });
        editing.select({});
        context.session.finishEdit();
    }
    ImGui::EndPopup();
}

void AnimationPanel::drawTrackMenu(EditorContext& context)
{
    if (!ImGui::BeginPopup(kTrackMenu)) {
        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    if (ImGui::MenuItem(tr("editor.animation.deleteTrack").c_str()) && m_menuTrack) {
        const std::size_t track = *m_menuTrack;
        editing.change([&](AnimationData& data) {
            if (track < data.tracks.size()) {
                data.tracks.erase(data.tracks.begin() + static_cast<std::ptrdiff_t>(track));
            }
        });
        editing.select({});
        context.session.finishEdit();
    }
    ImGui::EndPopup();
}

void AnimationPanel::drawEventMenu(EditorContext& context, const AnimationData& animation)
{
    if (!ImGui::BeginPopup(kEventMenu)) {
        return;
    }
    AnimationEditing& editing = context.session.animationEditing();
    if (!m_selectedEvent || *m_selectedEvent >= animation.events.size()) {
        // Новое событие в выбранное время: метод потом задают здесь же.
        if (ImGui::MenuItem(tr("editor.animation.addEvent").c_str())) {
            const float time = m_menuTime;
            editing.change([&](AnimationData& data) {
                data.events.push_back({.time = time, .node = "", .component = "", .method = "method"});
            });
            context.session.finishEdit();
            const AnimationData* changed = editing.data();
            for (std::size_t i = 0; changed && i < changed->events.size(); ++i) {
                if (changed->events[i].time == time) {
                    m_selectedEvent = i;
                }
            }
        }
        ImGui::EndPopup();

        return;
    }
    const std::size_t index = *m_selectedEvent;
    AnimationEvent event = animation.events[index];
    bool changed = false;
    ImGui::TextDisabled("%s", std::format("{:.2f} s", event.time).c_str());
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed = ImGui::InputTextWithHint("##node", tr("editor.animation.eventNode").c_str(), &event.node) || changed;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed = ImGui::InputTextWithHint("##component", tr("editor.animation.eventComponent").c_str(), &event.component)
              || changed;
    // Методы без параметров у типа компонента: их можно вызвать событием.
    const TypeInfo* type = event.component.empty()
                               ? nullptr
                               : context.registry.find(event.component.substr(0, event.component.find('#')));
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::BeginCombo("##method", event.method.c_str())) {
        if (type) {
            for (const Method* method : context.registry.methods(*type)) {
                if (method->parameters().empty()
                    && ImGui::Selectable(method->name().c_str(), method->name() == event.method)) {
                    event.method = method->name();
                    changed = true;
                }
            }
        }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    changed = ImGui::InputTextWithHint("##methodName", tr("editor.animation.eventMethod").c_str(), &event.method)
              || changed;
    if (changed && !event.method.empty()) {
        editing.change(
            [&](AnimationData& data) {
                if (index < data.events.size()) {
                    data.events[index] = event;
                }
            },
            true
        );
    }
    if (ImGui::MenuItem(tr("editor.animation.deleteEvent").c_str(), "Delete")) {
        editing.change([&](AnimationData& data) {
            data.events.erase(data.events.begin() + static_cast<std::ptrdiff_t>(index));
        });
        m_selectedEvent.reset();
        context.session.finishEdit();
    }
    ImGui::EndPopup();
    if (!ImGui::IsPopupOpen(kEventMenu)) {
        context.session.finishEdit();
    }
}

} // namespace yqlora::editor
