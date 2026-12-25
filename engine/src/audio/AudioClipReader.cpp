#include "yqlora/audio/AudioClipReader.hpp"

#include "yqlora/audio/AudioClip.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <utility>

namespace yqlora {

// Источник miniaudio по loadMode: готовые кадры или декодер файла.
struct AudioClipReader::Source {
    ma_audio_buffer_ref buffer{};
    ma_decoder decoder{};
    bool decoding = false;
};

AudioClipReader::AudioClipReader(std::shared_ptr<const AudioClipData> clip)
    : m_clip(std::move(clip))
    , m_state(std::make_unique<Source>())
{
    if (!m_clip || m_clip->frames == 0) {
        return;
    }
    if (m_clip->import.loadMode == AudioLoadMode::Decompress) {
        if (ma_audio_buffer_ref_init(
                ma_format_f32,
                m_clip->channels,
                m_clip->samples.data(),
                m_clip->frames,
                &m_state->buffer
            )
            == MA_SUCCESS) {
            // Буфер miniaudio частоты не знает (0): без неё время в секундах
            // бесконечно, а звук не приводится к частоте устройства.
            m_state->buffer.sampleRate = m_clip->sampleRate;
            m_source = &m_state->buffer;
        }

        return;
    }
    const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, m_clip->channels, 0);
    if (ma_decoder_init_memory(m_clip->bytes.data(), m_clip->bytes.size(), &config, &m_state->decoder) == MA_SUCCESS) {
        m_state->decoding = true;
        m_source = &m_state->decoder;
    }
}

AudioClipReader::~AudioClipReader()
{
    if (m_state->decoding) {
        ma_decoder_uninit(&m_state->decoder);
    } else if (m_source) {
        ma_audio_buffer_ref_uninit(&m_state->buffer);
    }
}

std::uint64_t AudioClipReader::read(std::span<float> out)
{
    if (!m_source) {
        return 0;
    }
    ma_uint64 read = 0;
    ma_data_source_read_pcm_frames(m_source, out.data(), out.size() / m_clip->channels, &read);

    return read;
}

bool AudioClipReader::seek(std::uint64_t frame)
{
    return m_source && ma_data_source_seek_to_pcm_frame(m_source, std::min(frame, m_clip->frames)) == MA_SUCCESS;
}

} // namespace yqlora
