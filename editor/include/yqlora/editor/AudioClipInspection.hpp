#pragma once

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace yqlora {

class AudioVoice;

} // namespace yqlora

namespace yqlora::editor {

class EditorSession;

// Столбец формы волны: самый низкий и самый высокий отсчёт всех каналов в
// его доле звука, -1..1.
struct WaveformColumn {
    float low = 0.0f;
    float high = 0.0f;

    bool operator==(const WaveformColumn&) const = default;
};

// Форма волны в columns столбцов по всей длине. Звук читается целиком (у
// Stream - декодируется), поэтому её считают один раз на ревизию клипа.
std::vector<WaveformColumn> audioWaveform(const std::shared_ptr<const AudioClipData>& clip, std::size_t columns);

// Что инспектор звука показывает: сам звук (длина, каналы, частота) и
// настройки импорта, как они записаны в .meta.
struct AudioClipInspection {
    std::shared_ptr<const AudioClipData> clip;
    std::uint64_t revision = 0;
    AudioClipImport import;
    // Настройки импорта можно менять (isResourceFile).
    bool editable = false;
};

// nullopt, если id - не звук проекта или он не загрузился.
std::optional<AudioClipInspection> inspectAudioClip(EditorSession& session, ResourceId id);

// См. applyImportSettings в ResourceInspection.hpp.
bool applyAudioClipImport(EditorSession& session, ResourceId id, const AudioClipImport& settings);

// Прослушивание звука в редакторе: один звук за раз, плоско, мимо шин и
// сцены, слышно и без Play. Новый play останавливает прежний.
class AudioPreview {
public:
    explicit AudioPreview(EditorSession& session);
    ~AudioPreview();

    AudioPreview(const AudioPreview&) = delete;
    AudioPreview& operator=(const AudioPreview&) = delete;

    // false - звука нет или он не открылся.
    bool play(ResourceId id);
    void stop();

    // Играет звук id.
    bool playing(ResourceId id) const;

    // Где звук сейчас, секунды; 0 - не играет.
    double time() const;

    // Каждый кадр: доигравший звук отпускается.
    void update();

private:
    EditorSession& m_session;
    ResourceId m_id = 0;
    std::unique_ptr<AudioVoice> m_voice;
};

} // namespace yqlora::editor
