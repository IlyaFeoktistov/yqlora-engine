#include "yqlora/editor/ui/panels/ProfilerPanel.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"

#include "yqlora/core/EngineServices.hpp"
#include "yqlora/debug/FrameStats.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ProfilerReport.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace yqlora::editor {

namespace {

constexpr float kGraphHeight = 70.0f;
// Высота столбца графика кадров - до этой длины кадра.
constexpr float kGraphMs = 50.0f;
constexpr float kBudget60 = 1000.0f / 60.0f;
constexpr float kBudget30 = 1000.0f / 30.0f;
constexpr float kRowHeight = 18.0f;
constexpr float kTrackLabelWidth = 90.0f;
constexpr float kMinZoom = 1.0f;
constexpr float kMaxZoom = 64.0f;
constexpr float kZoomStep = 1.25f;
// Зона уже этого числа пикселей текста не получает.
constexpr float kMinLabelWidth = 30.0f;
constexpr int kTableColumns = 4;
constexpr int kGpuColumns = 2;
constexpr float kTableHeight = 260.0f;
constexpr double kNanosecondsPerMillisecond = 1.0e6;
// Насыщенность и яркость цветов зон: оттенок - от имени.
constexpr float kZoneSaturation = 0.45f;
constexpr float kZoneValue = 0.75f;
constexpr float kHueRange = 1000.0f;

const ImVec4 kGood{0.3f, 0.8f, 0.3f, 1.0f};
const ImVec4 kSlow{0.9f, 0.75f, 0.2f, 1.0f};
const ImVec4 kBad{0.9f, 0.3f, 0.25f, 1.0f};
const ImVec4 kSelected{1.0f, 1.0f, 1.0f, 1.0f};
const ImVec4 kBudgetLine{1.0f, 1.0f, 1.0f, 0.3f};
const ImVec4 kZoneText{0.0f, 0.0f, 0.0f, 1.0f};

ImU32 zoneColor(const char* name)
{
    const std::size_t hash = std::hash<std::string_view>{}(name);
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    ImGui::ColorConvertHSVtoRGB(
        static_cast<float>(hash % static_cast<std::size_t>(kHueRange)) / kHueRange,
        kZoneSaturation,
        kZoneValue,
        r,
        g,
        b
    );

    return ImGui::GetColorU32(ImVec4(r, g, b, 1.0f));
}

ImVec4 frameColor(double milliseconds)
{
    return milliseconds <= kBudget60 ? kGood : milliseconds <= kBudget30 ? kSlow : kBad;
}

void drawZoneTable(const ProfileCapture& capture)
{
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("zones", kTableColumns, flags, ImVec2(0.0f, kTableHeight))) {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(tr("editor.profiler.zone").c_str(), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(tr("editor.profiler.calls").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn(tr("editor.profiler.total").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn(tr("editor.profiler.self").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (const ProfileZoneRow& row : profileZoneTable(capture)) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(row.name.c_str());
        ImGui::TableNextColumn();
        ImGui::Text("%zu", row.calls);
        ImGui::TableNextColumn();
        ImGui::Text("%.3f", row.totalMs);
        ImGui::TableNextColumn();
        ImGui::Text("%.3f", row.selfMs);
    }
    ImGui::EndTable();
}

void drawGpuPasses(const FrameStats& stats)
{
    if (stats.size() == 0 || stats.at(0).gpuPasses.empty()) {
        ImGui::TextDisabled("%s", tr("editor.profiler.noGpu").c_str());

        return;
    }
    const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("gpu", kGpuColumns, flags, ImVec2(0.0f, kTableHeight))) {
        return;
    }
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn(tr("editor.profiler.pass").c_str(), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(tr("editor.profiler.total").c_str(), ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableHeadersRow();
    for (const GpuPassTime& pass : stats.at(0).gpuPasses) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::Indent(static_cast<float>(pass.depth) * ImGui::GetStyle().IndentSpacing);
        ImGui::TextUnformatted(pass.name.c_str());
        ImGui::Unindent(static_cast<float>(pass.depth) * ImGui::GetStyle().IndentSpacing);
        ImGui::TableNextColumn();
        ImGui::Text("%.3f", pass.milliseconds);
    }
    ImGui::EndTable();
}

} // namespace

void ProfilerPanel::drawFrames()
{
    Profiler& owner = profiler();
    const std::size_t frames = owner.frames();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::InvisibleButton("frames", ImVec2(width, kGraphHeight));
    const bool clicked = ImGui::IsItemClicked();
    const float bar = width / static_cast<float>(kProfileFrames);
    for (std::size_t age = 0; age < frames; ++age) {
        const double milliseconds = frameMilliseconds(owner.frame(age));
        const float height = std::min(static_cast<float>(milliseconds) / kGraphMs, 1.0f) * kGraphHeight;
        const float x = origin.x + width - bar * static_cast<float>(age + 1);
        const bool selected = m_selected == age;
        draw->AddRectFilled(
            ImVec2(x, origin.y + kGraphHeight - height),
            ImVec2(x + std::max(bar - 1.0f, 1.0f), origin.y + kGraphHeight),
            ImGui::GetColorU32(selected ? kSelected : frameColor(milliseconds))
        );
    }
    for (const float budget : {kBudget60, kBudget30}) {
        const float y = origin.y + kGraphHeight * (1.0f - budget / kGraphMs);
        draw->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + width, y), ImGui::GetColorU32(kBudgetLine));
    }
    // Щелчок по столбцу выбирает кадр и останавливает запись: иначе он уплывёт.
    if (clicked && frames > 0) {
        const float fromRight = origin.x + width - ImGui::GetIO().MousePos.x;
        const auto age = static_cast<std::size_t>(std::max(fromRight, 0.0f) / bar);
        if (age < frames) {
            m_selected = age;
            m_recording = false;
        }
    }
}

void ProfilerPanel::drawTimeline(const ProfileCapture& capture)
{
    const double length = static_cast<double>(std::max<std::int64_t>(capture.frame.end - capture.frame.start, 1));
    ImGui::BeginChild("timeline", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    if (ImGui::IsWindowHovered() && ImGui::GetIO().KeyCtrl && ImGui::GetIO().MouseWheel != 0.0f) {
        m_zoom = std::clamp(
            m_zoom * (ImGui::GetIO().MouseWheel > 0.0f ? kZoomStep : 1.0f / kZoomStep),
            kMinZoom,
            kMaxZoom
        );
    }
    const float width = (ImGui::GetContentRegionAvail().x - kTrackLabelWidth) * m_zoom;
    ImDrawList* draw = ImGui::GetWindowDrawList();
    for (const ProfileTrack& track : capture.tracks) {
        std::uint32_t depth = 0;
        for (const ProfileEvent& event : track.events) {
            depth = std::max(depth, event.depth + 1);
        }
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::TextUnformatted(track.thread.c_str());
        ImGui::SetCursorScreenPos(origin);
        ImGui::Dummy(ImVec2(kTrackLabelWidth + width, kRowHeight * static_cast<float>(depth)));
        const float left = origin.x + kTrackLabelWidth;
        for (const ProfileEvent& event : track.events) {
            const auto x0 = left
                            + static_cast<float>(static_cast<double>(event.start - capture.frame.start) / length)
                                  * width;
            const auto x1 = left
                            + static_cast<float>(static_cast<double>(event.end - capture.frame.start) / length) * width;
            const float y = origin.y + kRowHeight * static_cast<float>(event.depth);
            const ImVec2 min(x0, y);
            const ImVec2 max(std::max(x1, x0 + 1.0f), y + kRowHeight - 1.0f);
            draw->AddRectFilled(min, max, zoneColor(event.name));
            if (max.x - min.x > kMinLabelWidth) {
                draw->PushClipRect(min, max, true);
                draw->AddText(ImVec2(min.x + 2.0f, min.y + 1.0f), ImGui::GetColorU32(kZoneText), event.name);
                draw->PopClipRect();
            }
            if (ImGui::IsMouseHoveringRect(min, max)) {
                ImGui::SetTooltip(
                    "%s\n%.3f ms",
                    event.name,
                    static_cast<double>(event.end - event.start) / kNanosecondsPerMillisecond
                );
            }
        }
        ImGui::Separator();
    }
    ImGui::EndChild();
}

void ProfilerPanel::draw(EditorContext& context)
{
    Profiler& owner = profiler();
    FrameStats& stats = context.session.services().stats();
    if (!beginWindow(context)) {
        // Закрытое окно ничего не пишет.
        owner.setEnabled(false);
        stats.setProfiling(false);
        ImGui::End();

        return;
    }
    owner.setEnabled(m_recording);
    stats.setProfiling(m_recording);
    if (ImGui::Checkbox(tr("editor.profiler.record").c_str(), &m_recording) && m_recording) {
        m_selected.reset();
    }
    ImGui::SetItemTooltip("%s", tr("editor.profiler.recordHelp").c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("%s", tr("editor.profiler.hint").c_str());
    drawFrames();
    if (owner.frames() == 0) {
        ImGui::TextDisabled("%s", tr("editor.profiler.empty").c_str());
        ImGui::End();

        return;
    }
    const std::size_t age = m_selected.value_or(0);
    const ProfileCapture capture = owner.capture(age);
    ImGui::Text("%s: %.2f ms", tr("editor.profiler.frame").c_str(), frameMilliseconds(capture.frame));
    if (ImGui::BeginTabBar("views")) {
        if (ImGui::BeginTabItem(tr("editor.profiler.timeline").c_str())) {
            drawTimeline(capture);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("editor.profiler.zones").c_str())) {
            drawZoneTable(capture);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem(tr("editor.profiler.gpu").c_str())) {
            drawGpuPasses(stats);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

} // namespace yqlora::editor
