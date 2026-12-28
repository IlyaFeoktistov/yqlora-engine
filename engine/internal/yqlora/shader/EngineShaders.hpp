#pragma once

#include "yqlora/core/Export.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace yqlora {

// Шейдеры движка вшиты в библиотеку (engine/shaders). Путь к ним в
// компиляторе начинается с этой приставки: "engine:mesh.vert",
// "engine:include/yqlora/uniforms.glsl"; ошибки показывают его же.
inline constexpr std::string_view kEngineShaderScheme = "engine:";
// #include <yqlora/...> ищется здесь.
inline constexpr std::string_view kEngineShaderIncludeDir = "include/";

// Шейдер, подключивший этот файл, - шейдер неба (ShaderKind::Sky).
inline constexpr std::string_view kSkyShaderInclude = "include/yqlora/sky.glsl";
// Шейдер неба, подключивший этот файл, рисует облака: у него есть вариант
// облаков (ShaderData::cloudsDesc).
inline constexpr std::string_view kCloudsShaderInclude = "include/yqlora/clouds.glsl";
// Шейдер, подключивший этот файл, - шейдер частиц (ShaderKind::Particle).
inline constexpr std::string_view kParticlesShaderInclude = "include/yqlora/particles.glsl";
// Шейдер, подключивший этот файл, - свой эффект постобработки (ShaderKind::Post).
inline constexpr std::string_view kPostShaderInclude = "include/yqlora/post.glsl";
// Шейдер, подключивший этот файл, - шейдер декали (ShaderKind::Decal).
inline constexpr std::string_view kDecalShaderInclude = "include/yqlora/decal.glsl";
// Шейдер, подключивший этот файл, - шейдер ландшафта (ShaderKind::Terrain).
inline constexpr std::string_view kTerrainShaderInclude = "include/yqlora/terrain.glsl";

// Файл из engine/shaders по пути без приставки; nullopt - такого нет.
YQLORA_API std::optional<std::string_view> engineShaderFile(std::string_view path);

// Хеш всех исходников шейдеров движка: по нему видно, что подготовленные
// шейдеры (набор движка, шейдеры проекта в кэше импорта) сделаны из этих же
// исходников.
YQLORA_API std::uint64_t engineShaderSourcesHash();

inline std::string engineShaderPath(std::string_view path)
{
    return std::string(kEngineShaderScheme) + std::string(path);
}

} // namespace yqlora
