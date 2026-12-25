#include "yqlora/editor/ui/inspectors/AudioClipInspector.hpp"

#include "yqlora/editor/ui/core/EditorContext.hpp"
#include "yqlora/editor/ui/style/Icons.hpp"
#include "yqlora/editor/ui/style/Theme.hpp"
#include "yqlora/editor/ui/widgets/EnumCombo.hpp"

#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/i18n/Translate.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace yqlora::editor {

namespace {

// Высота формы волны, строк текста.
constexpr float kWaveformLines = 4.0f;

void tooltip(const char* key)
{
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", tr(key).c_str());
    }
}

} // namespace

void AudioClipInspector::reset()
{
    m_import.reset();
    m_waveform.clear();
    m_waveformRevision = 0;
    m_waveformColumns = 0;
}

void AudioClipInspector::draw(EditorContext& context, ResourceId id)
{
    const auto inspection = inspectAudioClip(context.session, id);
    if (!inspection) {
        return;
    }
    if (!m_import) {
        m_import = inspection->import;
    }
    const AudioClipData& clip = *inspection->clip;
    ImGui::Spacing();
    ImGui::Text("%s: %.2f %s", tr("editor.audio.length").c_str(), clip.seconds(), tr("editor.audio.seconds").c_str());
    ImGui::Text("%s: %u", tr("editor.audio.channels").c_str(), clip.channels);
    ImGui::Text("%s: %u %s", tr("editor.audio.sampleRate").c_str(), clip.sampleRate, tr("editor.audio.hertz").c_str());

    // Форма волны: столбец на пиксель, считается заново, когда меняется
    // звук или ширина панели.
    const float width = std::max(ImGui::GetContentRegionAvail().x, 1.0f);
    const float height = ImGui::GetTextLineHeight() * kWaveformLines;
    const auto columns = static_cast<std::size_t>(width);
    if (m_waveformRevision != inspection->revision || m_waveformColumns != columns) {
        m_waveform = audioWaveform(inspection->clip, columns);
        m_waveformRevision = inspection->revision;
        m_waveformColumns = columns;
    }
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("waveform", ImVec2(width, height));
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const EditorColors& colors = context.theme.colors();
    draw->AddRectFilled(origin, ImVec2(origin.x + width, origin.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg));
    const float middle = origin.y + height * 0.5f;
    const ImU32 wave = ImGui::GetColorU32(ImGuiCol_PlotLines);
    for (std::size_t column = 0; column < m_waveform.size(); ++column) {
        const float x = origin.x + static_cast<float>(column) + 0.5f;
        const WaveformColumn& value = m_waveform[column];
        const float top = middle - std::clamp(value.high, -1.0f, 1.0f) * height * 0.5f;
        const float bottom = middle - std::clamp(value.low, -1.0f, 1.0f) * height * 0.5f;
        draw->AddLine(ImVec2(x, top), ImVec2(x, std::max(bottom, top + 1.0f)), wave);
    }
    AudioPreview& preview = context.session.audioPreview();
    const bool playing = preview.playing(id);
    if (playing && clip.seconds() > 0.0) {
        const float x = origin.x + width * static_cast<float>(preview.time() / clip.seconds());
        draw->AddLine(ImVec2(x, origin.y), ImVec2(x, origin.y + height), toImU32(colors.playMode));
    }
    const std::string label = playing ? std::string(icons::kStop) + " " + tr("editor.audio.stop")
                                      : std::string(icons::kPlay) + " " + tr("editor.audio.play");
    if (ImGui::Button(label.c_str(), ImVec2(-FLT_MIN, 0.0f))) {
        if (playing) {
            preview.stop();
        } else {
            preview.play(id);
        }
    }

    ImGui::SeparatorText(tr("editor.resource.import").c_str());
    ImGui::BeginDisabled(!inspection->editable);
    enumCombo(tr("editor.audio.loadMode").c_str(), m_import->loadMode);
    tooltip("editor.audio.loadModeHelp");
    ImGui::Checkbox(tr("editor.audio.forceMono").c_str(), &m_import->forceMono);
    tooltip("editor.audio.forceMonoHelp");
    ImGui::EndDisabled();
    if (!inspection->editable) {
        return;
    }
    switch (importButtons(*m_import != inspection->import)) {
    case ImportAction::Apply: applyAudioClipImport(context.session, id, *m_import); break;
    case ImportAction::Revert: m_import = inspection->import; break;
    case ImportAction::None: break;
    }
}

} // namespace yqlora::editor
