#include "yqlora/audio/AudioVoice.hpp"

#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/audio/AudioClipReader.hpp"
#include "yqlora/audio/AudioSpatialNode.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace yqlora {

namespace {

// Ниже звук уже не слышно как звук, а ma_sound с нулевой высотой стоит.
constexpr float kMinPitch = 0.01f;

} // namespace

struct AudioVoice::Sound {
    ma_sound sound{};
};

AudioVoice::AudioVoice(
    ma_engine& engine,
    std::shared_ptr<const AudioClipData> clip,
    ma_sound* group,
    std::uint64_t revision,
    const Acoustics* acoustics,
    void* reverb
)
    : m_engine(engine)
    , m_clip(std::move(clip))
    , m_reader(std::make_unique<AudioClipReader>(m_clip))
    , m_sound(std::make_unique<Sound>())
{
    if (!m_reader->valid()) {
        return;
    }
    // Пространство считает движок (spatialize, узел Steam Audio), а не
    // miniaudio: так spatial смешивает плоский звук с объёмным.
    ma_sound_config config = ma_sound_config_init_2(&engine);
    config.pDataSource = m_reader->dataSource();
    config.flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
    if (acoustics && acoustics->ready()) {
        auto spatial = std::make_unique<AudioSpatialNode>(engine, *acoustics, m_clip->channels);
        if (spatial->valid()) {
            m_spatial = std::move(spatial);
        }
    }
    if (m_spatial) {
        // Каналы клипа как есть: моно в узел приходит моно.
        config.channelsOut = MA_SOUND_SOURCE_CHANNEL_COUNT;
        config.pInitialAttachment = m_spatial->node();
        void* target = group ? static_cast<void*>(group) : static_cast<void*>(ma_engine_get_endpoint(&engine));
        ma_node_attach_output_bus(m_spatial->node(), 0, target, 0);
        if (reverb) {
            ma_node_attach_output_bus(m_spatial->node(), 1, reverb, 0);
        }
    } else if (group) {
        config.pInitialAttachment = group;
    }
    m_ready = ma_sound_init_ex(&engine, &config, &m_sound->sound) == MA_SUCCESS;
    m_group = group;
    m_groupRevision = revision;
}

AudioVoice::~AudioVoice()
{
    // Звук отключается от графа раньше, чем уходит его читатель.
    if (m_ready) {
        ma_sound_uninit(&m_sound->sound);
    }
}

void AudioVoice::setLooping(bool loop)
{
    m_loop = loop;
    if (m_ready) {
        ma_sound_set_looping(&m_sound->sound, loop ? MA_TRUE : MA_FALSE);
    }
}

void AudioVoice::setOutput(ma_sound* group, std::uint64_t revision)
{
    if (!m_ready || (group == m_group && revision == m_groupRevision)) {
        return;
    }
    m_group = group;
    m_groupRevision = revision;
    void* target = group ? static_cast<void*>(group) : static_cast<void*>(ma_engine_get_endpoint(&m_engine));
    void* output = m_spatial ? m_spatial->node() : static_cast<void*>(&m_sound->sound);
    ma_node_attach_output_bus(output, 0, target, 0);
}

void AudioVoice::setSpatial(const SpatialNodeParams& params)
{
    if (m_spatial) {
        m_spatial->setParams(params);
    }
}

void AudioVoice::apply(float volume, float pan, float pitch)
{
    m_volume = std::max(volume, 0.0f);
    m_pitch = std::max(pitch, kMinPitch);
    if (m_ready) {
        ma_sound_set_volume(&m_sound->sound, m_volume);
        // С узлом Steam Audio направление - его дело (setSpatial).
        ma_sound_set_pan(&m_sound->sound, m_spatial ? 0.0f : std::clamp(pan, -1.0f, 1.0f));
        ma_sound_set_pitch(&m_sound->sound, m_pitch);
    }
}

bool AudioVoice::audible() const
{
    return m_ready && m_playing && !m_paused && !m_held && !m_virtual;
}

void AudioVoice::sync()
{
    if (!m_ready) {
        return;
    }
    const bool running = ma_sound_is_playing(&m_sound->sound) == MA_TRUE;
    // Доигравший звук miniaudio остановил сам; запуск начал бы его сначала,
    // а конец заберёт takeFinished. Сначала его начинает только play.
    const bool ended = !running && !m_restart && ma_sound_at_end(&m_sound->sound) == MA_TRUE;
    if (audible() && !running && !ended) {
        m_restart = false;
        ma_sound_start(&m_sound->sound);
    } else if (!audible() && running) {
        ma_sound_stop(&m_sound->sound);
    }
}

void AudioVoice::play()
{
    if (!m_ready) {
        return;
    }
    m_playing = true;
    m_paused = false;
    m_restart = true;
    seek(0.0);
    sync();
}

void AudioVoice::stop()
{
    m_playing = false;
    m_paused = false;
    sync();
    seek(0.0);
}

void AudioVoice::setPaused(bool paused)
{
    m_paused = paused;
    sync();
}

void AudioVoice::setHeld(bool held)
{
    m_held = held;
    sync();
}

void AudioVoice::setVirtual(bool isVirtual)
{
    if (isVirtual == m_virtual) {
        return;
    }
    if (isVirtual) {
        m_virtualTime = time();
        m_virtual = true;
        sync();

        return;
    }
    m_virtual = false;
    const double length = this->length();
    seek(m_loop && length > 0.0 ? std::fmod(m_virtualTime, length) : std::min(m_virtualTime, length));
    sync();
}

void AudioVoice::advance(float seconds)
{
    if (m_virtual && m_playing && !m_paused && !m_held) {
        m_virtualTime += static_cast<double>(seconds) * m_pitch;
    }
}

bool AudioVoice::takeFinished()
{
    if (!m_ready || !m_playing || m_loop) {
        return false;
    }
    const bool ended = m_virtual ? m_virtualTime >= length() : ma_sound_at_end(&m_sound->sound) == MA_TRUE;
    if (!ended) {
        return false;
    }
    m_playing = false;
    m_paused = false;
    sync();

    return true;
}

double AudioVoice::time() const
{
    if (m_virtual) {
        return m_virtualTime;
    }
    float cursor = 0.0f;
    if (m_ready) {
        ma_sound_get_cursor_in_seconds(&m_sound->sound, &cursor);
    }

    return cursor;
}

void AudioVoice::seek(double seconds)
{
    if (!m_ready) {
        return;
    }
    const double clamped = std::clamp(seconds, 0.0, length());
    m_virtualTime = clamped;
    const auto frame = static_cast<std::uint64_t>(clamped * m_clip->sampleRate);
    // Стоящий звук аудиопоток не читает: перейти можно сразу, и time() сразу
    // верное. Звучащий переходит в следующем куске звука.
    if (ma_sound_is_playing(&m_sound->sound) == MA_TRUE) {
        ma_sound_seek_to_pcm_frame(&m_sound->sound, frame);
    } else {
        m_reader->seek(frame);
    }
}

double AudioVoice::length() const
{
    return m_clip ? m_clip->seconds() : 0.0;
}

} // namespace yqlora
