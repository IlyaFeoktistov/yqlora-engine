#include "yqlora/editor/AudioClipInspection.hpp"

#include "yqlora/audio/AudioClipReader.hpp"
#include "yqlora/audio/AudioRuntime.hpp"
#include "yqlora/audio/AudioVoice.hpp"
#include "yqlora/core/EngineServices.hpp"
#include "yqlora/editor/EditorSession.hpp"
#include "yqlora/editor/ResourceInspection.hpp"
#include "yqlora/resource/ResourceCache.hpp"

#include <algorithm>

namespace yqlora::editor {

namespace {

// Кадров за одно чтение при разборе формы волны.
constexpr std::size_t kChunkFrames = 4096;

} // namespace

std::vector<WaveformColumn> audioWaveform(const std::shared_ptr<const AudioClipData>& clip, std::size_t columns)
{
    if (!clip || clip->frames == 0 || clip->channels == 0 || columns == 0) {
        return {};
    }
    AudioClipReader reader(clip);
    if (!reader.valid()) {
        return {};
    }
    std::vector<WaveformColumn> result(columns);
    std::vector<bool> touched(columns, false);
    std::vector<float> chunk(kChunkFrames * clip->channels);
    std::uint64_t frame = 0;
    while (const std::uint64_t read = reader.read(chunk)) {
        for (std::uint64_t i = 0; i < read; ++i, ++frame) {
            const auto column = static_cast<std::size_t>(
                std::min<std::uint64_t>(frame * columns / clip->frames, columns - 1)
            );
            WaveformColumn& target = result[column];
            for (std::uint32_t channel = 0; channel < clip->channels; ++channel) {
                const float sample = chunk[i * clip->channels + channel];
                if (!touched[column]) {
                    target = {sample, sample};
                    touched[column] = true;
                } else {
                    target.low = std::min(target.low, sample);
                    target.high = std::max(target.high, sample);
                }
            }
        }
    }

    return result;
}

std::optional<AudioClipInspection> inspectAudioClip(EditorSession& session, ResourceId id)
{
    const LoadedData<AudioClipData> loaded = session.resources().get<AudioClipData>(id);
    auto clip = loaded ? session.resources().share<AudioClipData>(id) : nullptr;
    if (!clip) {
        return std::nullopt;
    }
    const bool editable = isResourceFile(session, id);

    return AudioClipInspection{
        .clip = clip,
        .revision = loaded.revision,
        .import = editable ? audioClipImportFromJson(importSettingsOf(session, id)) : clip->import,
        .editable = editable,
    };
}

bool applyAudioClipImport(EditorSession& session, ResourceId id, const AudioClipImport& settings)
{
    return applyImportSettings(session, id, toJson(settings));
}

AudioPreview::AudioPreview(EditorSession& session)
    : m_session(session)
{
}

AudioPreview::~AudioPreview() = default;

bool AudioPreview::play(ResourceId id)
{
    stop();
    auto clip = m_session.resources().share<AudioClipData>(id);
    if (!clip) {
        return false;
    }
    auto voice = std::make_unique<AudioVoice>(m_session.services().audio().engine(), std::move(clip));
    if (!voice->valid()) {
        return false;
    }
    voice->apply(1.0f, 0.0f, 1.0f);
    voice->play();
    m_voice = std::move(voice);
    m_id = id;

    return true;
}

void AudioPreview::stop()
{
    m_voice.reset();
    m_id = 0;
}

bool AudioPreview::playing(ResourceId id) const
{
    return m_voice && m_id == id && m_voice->playing();
}

double AudioPreview::time() const
{
    return m_voice && m_voice->playing() ? m_voice->time() : 0.0;
}

void AudioPreview::update()
{
    if (m_voice && (m_voice->takeFinished() || !m_voice->playing())) {
        stop();
    }
}

} // namespace yqlora::editor
