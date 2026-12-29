#pragma once

#include "yqlora/editor/ui/core/EditorPanel.hpp"

#include "yqlora/debug/Profiler.hpp"

#include <cstddef>
#include <optional>

namespace yqlora::editor {

// Окно "Профайлер": запись зон (YQLORA_PROFILE_ZONE) всех потоков, пока
// окно открыто и запись включена; график последних кадров, по щелчку -
// кадр на шкале по потокам (вложенные зоны строками ниже) и таблица его
// зон по полному и собственному времени, проходы видеокарты - отдельно.
class ProfilerPanel final : public EditorPanel {
public:
    const char* id() const override
    {
        return "Profiler";
    }

    const char* titleKey() const override
    {
        return "editor.window.profiler";
    }

    void draw(EditorContext& context) override;

private:
    void drawFrames();
    void drawTimeline(const ProfileCapture& capture);

    bool m_recording = true;
    // Выбранный кадр (возраст в истории при остановленной записи); пусто -
    // последний законченный.
    std::optional<std::size_t> m_selected;
    float m_zoom = 1.0f;
};

} // namespace yqlora::editor
