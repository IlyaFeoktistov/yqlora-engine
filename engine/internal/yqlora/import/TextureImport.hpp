#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/render/TextureData.hpp"

#include <nlohmann/json.hpp>

namespace yqlora {

// Настройки импорта картинки в .meta: как её читать и как резать на девять частей.
struct TextureImport {
    TextureSampling sampling{};
    SliceBorders slice{};

    bool operator==(const TextureImport&) const = default;
};

// Настройки импорта текстуры из объекта JSON .meta. Ключа нет - значение по
// умолчанию; неизвестное значение - тоже, с предупреждением в логе.
// Границы разреза - не меньше 0.
YQLORA_API TextureImport textureImportFromJson(const nlohmann::json& import);

// Объект JSON для .meta; значения по умолчанию не пишутся.
YQLORA_API nlohmann::json toJson(const TextureImport& import);

} // namespace yqlora
