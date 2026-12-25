#pragma once

#include "yqlora/editor/ui/inspectors/ResourceKindInspector.hpp"

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/editor/AudioClipInspection.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace yqlora::editor {

// Звук: длина, каналы, частота, форма волны с кнопкой прослушивания и
// настройки импорта (как держать в памяти, свести в моно).
class AudioClipInspector final : public ResourceKindInspector {
public:
    void reset() override;
    void draw(EditorContext& context, ResourceId id) override;

private:
    // Правка настроек импорта; nullopt - ещё не начата.
    std::optional<AudioClipImport> m_import;
    // Форма волны, посчитанная для этой ревизии звука и ширины.
    std::vector<WaveformColumn> m_waveform;
    std::uint64_t m_waveformRevision = 0;
    std::size_t m_waveformColumns = 0;
};

} // namespace yqlora::editor
