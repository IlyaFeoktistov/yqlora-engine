#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace yqlora {

// Файлы, которые разбирает библиотека импорта (yqlora_import): что о них
// знает игра без неё. Загрузчики импорта берут отсюда расширения, вид и
// версию, поэтому ключ кэша импорта у игры и у редактора один, и игра
// находит подготовленное редактором.
struct SourceFormat {
    std::span<const std::string_view> extensions;
    std::string_view kind;
    std::span<const std::string_view> nestedKinds;
    std::uint32_t version = 1;
};

// Модели glTF (.gltf, .glb): модель, меши, материалы, текстуры.
YQLORA_API const SourceFormat& gltfSourceFormat();
// Картинки (.png, .jpg, .tga, .bmp, .hdr).
YQLORA_API const SourceFormat& imageSourceFormat();
// Шейдеры проекта (.yshader); версия - от исходников шейдеров движка.
YQLORA_API const SourceFormat& shaderSourceFormat();

// Загрузчик формата исходников: расширения, вид и версия - из его описания,
// разбор - у наследника.
class YQLORA_API SourceLoader : public ResourceLoader {
public:
    explicit SourceLoader(const SourceFormat& format)
        : m_format(format)
    {
    }

    std::span<const std::string_view> extensions() const final
    {
        return m_format.extensions;
    }

    std::string_view kind() const final
    {
        return m_format.kind;
    }

    std::span<const std::string_view> nestedKinds() const final
    {
        return m_format.nestedKinds;
    }

    std::uint32_t version() const final
    {
        return m_format.version;
    }

private:
    const SourceFormat& m_format;
};

// Загрузчик формата без разборщика: отдаёт только подготовленное (кэш
// импорта), а файл, которого там нет, - ошибкой с подсказкой. Так игра
// работает без библиотеки импорта; та заменяет его настоящим загрузчиком.
class YQLORA_API CookedOnlyLoader final : public SourceLoader {
public:
    using SourceLoader::SourceLoader;

    LoadResult load(const LoadRequest& request) const override;
};

} // namespace yqlora
