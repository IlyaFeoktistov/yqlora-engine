#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/rhi/Pipeline.hpp"
#include "yqlora/shader/ShaderData.hpp"
#include "yqlora/shader/UniformLayout.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Файл набора в папке ассетов движка.
inline constexpr std::string_view kEngineShaderPackFile = "shaders.ycook";

// Шейдеры движка, подготовленные при его сборке (yqlora-shader-cook):
// программы проходов (enginePrograms) и встроенные шейдеры-ресурсы
// (builtinShaders, по файлу). Движок их не компилирует.
struct EngineShaderPack {
    // Хеш исходников, из которых набор сделан (engineShaderSourcesHash).
    std::uint64_t sourcesHash = 0;
    std::map<std::string, rhi::ShaderDesc, std::less<>> programs;
    std::map<std::string, ShaderData, std::less<>> builtins;
};

YQLORA_API std::vector<std::uint8_t> writeEngineShaderPack(const EngineShaderPack& pack);
// nullopt - не набор шейдеров или испорчен.
YQLORA_API std::optional<EngineShaderPack> readEngineShaderPack(std::span<const std::uint8_t> bytes);

// Набор этого движка из папки ассетов, читается при первом обращении и
// дальше не меняется, как вшитые данные. Нет файла, он испорчен или сделан
// из других исходников - std::runtime_error: движок собран не до конца.
YQLORA_API const EngineShaderPack& engineShaderPack();

// Программа прохода name из набора, сверенная с блоками C++ layouts;
// std::runtime_error, если такой нет или блоки не совпадают.
YQLORA_API rhi::ShaderDesc engineProgram(std::string_view name, std::span<const UniformLayout* const> layouts = {});

// Встроенный шейдер-ресурс по пути файла внутри engine/shaders.
YQLORA_API const ShaderData& engineBuiltinShader(std::string_view file);

} // namespace yqlora
