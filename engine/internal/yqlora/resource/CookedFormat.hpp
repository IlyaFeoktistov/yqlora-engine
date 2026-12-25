#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/resource/ByteStream.hpp"
#include "yqlora/resource/ResourceId.hpp"
#include "yqlora/resource/ResourceLoader.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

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

// Ресурсы файла в двоичной форме, с ключами и ссылками на вложенные: так
// файл лежит в кэше импорта и в пакете игры. false, если у вида одного из
// них формы нет: тогда в out ничего не пишется.
YQLORA_API bool writeCookedResources(
    const CookedFormats& formats,
    std::span<const LoadedResource> resources,
    ByteWriter& out
);

// Обратное к writeCookedResources. nullopt, если запись испорчена или
// записана другой версией формы вида: её надо готовить заново.
YQLORA_API std::optional<std::vector<LoadedResource>> readCookedResources(const CookedFormats& formats, ByteReader& in);

// Формы видов движка: сцены и префабы, меши, модели, материалы, текстуры,
// шейдеры.
YQLORA_API void addEngineCookedFormats(CookedFormats& formats);

// Формы видов, по одной у своих данных.
CookedFormat sceneCookedFormat();
CookedFormat prefabCookedFormat();
CookedFormat meshCookedFormat();
CookedFormat skinCookedFormat();
CookedFormat animationCookedFormat();
CookedFormat modelCookedFormat();
CookedFormat materialCookedFormat();
CookedFormat textureCookedFormat();
CookedFormat shaderCookedFormat();

} // namespace yqlora
