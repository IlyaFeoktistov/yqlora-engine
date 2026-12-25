#include "yqlora/audio/AudioClipLoader.hpp"

#include "yqlora/audio/AudioClip.hpp"

#include <miniaudio.h>

#include <array>
#include <format>
#include <string>
#include <vector>

namespace yqlora {

namespace {

constexpr std::array<std::string_view, 4> kExtensions{".wav", ".flac", ".mp3", ".ogg"};
// Кадров за одно чтение при декодировании.
constexpr ma_uint64 kChunkFrames = 4096;

} // namespace

std::span<const std::string_view> AudioClipLoader::extensions() const
{
    return kExtensions;
}

std::string_view AudioClipLoader::kind() const
{
    return AudioClipData::kResourceKind;
}

LoadResult AudioClipLoader::load(const LoadRequest& request) const
{
    AudioClipData clip;
    clip.import = audioClipImportFromJson(request.import);
    const bool decompress = clip.import.loadMode == AudioLoadMode::Decompress;
    // 0 каналов и частоты - как в файле.
    const ma_decoder_config config = ma_decoder_config_init(ma_format_f32, clip.import.forceMono ? 1 : 0, 0);
    ma_decoder decoder;
    if (request.bytes.empty()
        || ma_decoder_init_memory(request.bytes.data(), request.bytes.size(), &config, &decoder) != MA_SUCCESS) {
        return loadError("not a WAV, FLAC, MP3 or Ogg Vorbis sound that can be read");
    }
    ma_format format = ma_format_unknown;
    ma_decoder_get_data_format(&decoder, &format, &clip.channels, &clip.sampleRate, nullptr, 0);
    std::vector<float> chunk(kChunkFrames * clip.channels);
    ma_result result = MA_SUCCESS;
    while (result == MA_SUCCESS) {
        ma_uint64 read = 0;
        result = ma_decoder_read_pcm_frames(&decoder, chunk.data(), kChunkFrames, &read);
        if (decompress) {
            clip.samples.insert(clip.samples.end(), chunk.begin(), chunk.begin() + read * clip.channels);
        }
        clip.frames += read;
        if (read < kChunkFrames && result == MA_SUCCESS) {
            result = MA_AT_END;
        }
    }
    ma_decoder_uninit(&decoder);
    if (result != MA_AT_END) {
        return loadError(std::format("the sound breaks off: {}", ma_result_description(result)));
    }
    if (clip.frames == 0) {
        return loadError("the sound is empty");
    }
    if (!decompress) {
        clip.bytes.assign(request.bytes);
    }
    LoadResult loaded;
    loaded.resources.push_back(makeLoadedResource(std::string(), std::move(clip)));

    return loaded;
}

} // namespace yqlora
