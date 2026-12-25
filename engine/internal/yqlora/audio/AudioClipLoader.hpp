#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <span>
#include <string_view>

namespace yqlora {

// Звуки WAV, FLAC, MP3 (декодеры miniaudio) и Ogg Vorbis (stb_vorbis). Файл
// декодируется целиком и при Stream: битый файл - ошибка загрузки, а не
// тишина посреди игры, и длина известна точно. В пакет игры звук идёт как
// есть, сжатым, и читается из памяти тем же загрузчиком.
class YQLORA_API AudioClipLoader final : public ResourceLoader {
public:
    std::span<const std::string_view> extensions() const override;
    std::string_view kind() const override;
    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
