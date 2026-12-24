#pragma once

#include "yqlora/import/ImportExport.hpp"

#include "yqlora/resource/SourceFormats.hpp"

namespace yqlora {

// Шейдеры проекта (.yshader, обе стадии в одном файле) в ShaderData.
// "#include "file"" ищется рядом с файлом внутри проекта,
// "#include <yqlora/...>" - в библиотеке движка. Ошибки компиляции, профиля
// и пометок - ошибка ресурса со всеми сообщениями "файл:строка: текст".
// Версия профиля, под которую написан шейдер, хранится в .meta
// (profileVersion); шейдер другой версии не загружается, его переводит
// перевод проекта.
class YQLORA_IMPORT_API ShaderLoader final : public SourceLoader {
public:
    ShaderLoader();

    LoadResult load(const LoadRequest& request) const override;

    // glslang - одно общее состояние на процесс: шейдеры готовятся в главном потоке.
    bool threadSafe() const override
    {
        return false;
    }
};

} // namespace yqlora
