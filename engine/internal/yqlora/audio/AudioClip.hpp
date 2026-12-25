#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceKinds.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Как звук держится в памяти.
enum class AudioLoadMode : std::uint8_t {
    // Весь звук декодирован при загрузке: короткие эффекты, которые
    // звучат часто и сразу.
    Decompress,
    // В памяти файл как есть, декодируется во время игры: музыка и долгий
    // фон, которые декодированными заняли бы десятки мегабайт.
    Stream,
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::AudioLoadMode, "Decompress", "Stream")

namespace yqlora {

// Настройки импорта звука в .meta.
struct AudioClipImport {
    AudioLoadMode loadMode = AudioLoadMode::Decompress;
    // Свести каналы в один: звук в пространстве всё равно один источник.
    bool forceMono = false;

    bool operator==(const AudioClipImport&) const = default;
};

// Настройки импорта звука из объекта JSON .meta. Ключа нет - значение по
// умолчанию; неизвестное значение - тоже, с предупреждением в логе.
YQLORA_API AudioClipImport audioClipImportFromJson(const nlohmann::json& import);

// Объект JSON для .meta; значения по умолчанию не пишутся.
YQLORA_API nlohmann::json toJson(const AudioClipImport& import);

// Звук (.wav, .flac, .mp3, .ogg). Каналы - после forceMono, частота - самого
// файла: к частоте устройства звук приводит движок при игре. Кадры читает
// AudioClipReader, одинаково при любом loadMode.
struct AudioClipData {
    static constexpr std::string_view kResourceKind = kinds::kAudioClip;

    AudioClipImport import;
    std::uint32_t channels = 0;
    std::uint32_t sampleRate = 0;
    std::uint64_t frames = 0;
    // Stream: файл как есть; Decompress - пусто.
    std::string bytes;
    // Decompress: весь звук, по channels чисел на кадр; Stream - пусто.
    std::vector<float> samples;

    double seconds() const
    {
        return sampleRate > 0 ? static_cast<double>(frames) / sampleRate : 0.0;
    }
};

} // namespace yqlora
