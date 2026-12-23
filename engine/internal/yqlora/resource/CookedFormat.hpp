#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/ResourceId.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <string_view>

namespace yqlora {

// Двоичная форма данных одного вида ресурса: так они лежат в кэше импорта и
// в пакете игры, и игра читает их без разбора исходного файла.
struct CookedFormat {
    std::string_view kind;
    // Растёт с каждым изменением записи: подготовленное прежней версией
    // готовится заново, а не читается неправильно.
    std::uint32_t version = 1;
    void (*write)(const void* data, ByteWriter& out) = nullptr;
    // nullptr - данные не читаются.
    std::shared_ptr<void> (*read)(ByteReader& in) = nullptr;
    // Ставит ID вложенного ресурса в поле field данных (NestedLink); nullptr
    // - ссылок на вложенные у этого вида не бывает.
    void (*link)(void* data, std::string_view field, ResourceId id) = nullptr;
};

// Форма вида T по функциям записи и чтения. Чтение должно прочитать данные
// целиком: недочитанные или лишние байты - испорченная запись.
template <typename T, void (*Write)(const T&, ByteWriter&), void (*Read)(ByteReader&, T&)>
CookedFormat cookedFormat(std::uint32_t version)
{
    return {
        .kind = T::kResourceKind,
        .version = version,
        .write =
            [](const void* data, ByteWriter& out) {
                Write(*static_cast<const T*>(data), out);
            },
        .read = [](ByteReader& in) -> std::shared_ptr<void> {
            auto data = std::make_shared<T>();
            Read(in, *data);

            return in.finished() ? data : nullptr;
        },
    };
}

// Формы по видам ресурсов.
class YQLORA_API CookedFormats {
public:
    void add(const CookedFormat& format);
    // nullptr - у вида двоичной формы нет: он читается из исходного файла.
    const CookedFormat* find(std::string_view kind) const;

private:
    std::map<std::string_view, CookedFormat, std::less<>> m_formats;
};

// Формы видов движка: сцены и префабы, меши, модели, материалы, текстуры,
// шейдеры.
YQLORA_API void addEngineCookedFormats(CookedFormats& formats);

// Формы видов, по одной у своих данных.
CookedFormat sceneCookedFormat();
CookedFormat prefabCookedFormat();
CookedFormat meshCookedFormat();
CookedFormat modelCookedFormat();
CookedFormat materialCookedFormat();
CookedFormat textureCookedFormat();
CookedFormat shaderCookedFormat();

} // namespace yqlora
