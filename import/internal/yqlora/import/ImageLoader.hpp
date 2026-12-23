#pragma once

#include "yqlora/import/ImportExport.hpp"

#include "yqlora/render/TextureData.hpp"
#include "yqlora/resource/SourceFormats.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Картинка из байтов файла (PNG, JPG, TGA, BMP, HDR) в TextureData, как её
// читает ImageLoader: так же читаются картинки из буфера модели. sampling -
// как её брать; у HDR цветовое пространство всегда линейное. nullopt и
// причина в error, если байты не картинка.
YQLORA_IMPORT_API std::optional<TextureData> decodeImage(
    std::string_view bytes,
    const TextureSampling& sampling,
    std::string& error
);

// Картинки (PNG, JPG, TGA, BMP, HDR) в TextureData, всегда RGBA: 8 бит на
// канал, а HDR - половинные float (PixelFormat::Rgba16Float), всегда
// линейные. Настройки импорта - TextureImport (textureImportFromJson).
class YQLORA_IMPORT_API ImageLoader final : public SourceLoader {
public:
    ImageLoader();

    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
