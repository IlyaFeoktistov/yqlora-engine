#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/render/TextureData.hpp"

#include <nlohmann/json.hpp>

namespace yqlora {

// Что в картинке: от этого зависит, как она сжимается и строит мипы.
enum class TextureUsage {
    // Цвет (sRGB) или данные (Linear) по четыре канала: BC7.
    Color,
    // Карта нормалей в касательном пространстве: два канала XY (BC5), Z
    // восстанавливает шейдер (normalFromMap); мипы - усреднённые нормали.
    NormalMap,
    // Один канал - красный (маска, высота): BC4.
    Mask,
};

} // namespace yqlora

YQLORA_ENUM_NAMES(yqlora::TextureUsage, "Color", "NormalMap", "Mask")

namespace yqlora {

// Настройки импорта картинки в .meta: как её читать, готовить для игры и
// резать на девять частей.
struct TextureImport {
    TextureSampling sampling{};
    TextureUsage usage = TextureUsage::Color;
    // Сжимать блоками (в 4-8 раз меньше видеопамяти). Без сжатия - пиксели
    // как есть: пиксельная графика, где важен каждый пиксель.
    bool compress = true;
    SliceBorders slice{};

    bool operator==(const TextureImport&) const = default;
};

// Настройки импорта текстуры из объекта JSON .meta. Ключа нет - значение по
// умолчанию; неизвестное значение - тоже, с предупреждением в логе.
// Границы разреза - не меньше 0.
YQLORA_IMPORT_API TextureImport textureImportFromJson(const nlohmann::json& import);

// Объект JSON для .meta; значения по умолчанию не пишутся.
YQLORA_IMPORT_API nlohmann::json toJson(const TextureImport& import);

} // namespace yqlora
