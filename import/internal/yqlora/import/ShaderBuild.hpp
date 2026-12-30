#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/import/ShaderCompiler.hpp"
#include "yqlora/rhi/Pipeline.hpp"
#include "yqlora/shader/UniformLayout.hpp"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace yqlora {

// Определения, которые получает каждая стадия: по ним одна стадия файла
// .yshader отличается от другой (#ifdef YQLORA_VERTEX).
inline constexpr char kVertexStageDefine[] = "YQLORA_VERTEX";
inline constexpr char kFragmentStageDefine[] = "YQLORA_FRAGMENT";
// Вариант шейдера неба для захвата неба в освещение (см. sky.glsl).
inline constexpr char kSkyCaptureDefine[] = "YQLORA_SKY_CAPTURE";
// Вариант облаков шейдера неба: вместо неба - облака вдоль луча (clouds.glsl).
inline constexpr char kSkyCloudsDefine[] = "YQLORA_SKY_CLOUDS";
// Вариант поверхностного шейдера только для глубины (карты теней материалов
// с альфа-тестом): shade() в нём ничего не считает (см. lighting.glsl).
inline constexpr char kDepthDefine[] = "YQLORA_DEPTH";
// Вариант векторов движения поверхностного шейдера (velocity.glsl).
inline constexpr char kVelocityDefine[] = "YQLORA_VELOCITY";
// Вариант запекания импостера поверхностного шейдера (lighting.glsl).
inline constexpr char kImpostorCaptureDefine[] = "YQLORA_IMPOSTOR_CAPTURE";

struct ShaderBuildRequest {
    std::string name{};
    // У файла .yshader оба пути одинаковые.
    std::string vertexPath{};
    std::string fragmentPath{};
    std::vector<ShaderDefine> defines{};
    // Блоки, которые шейдер делит со структурами C++ (кадр, вид, объект и
    // свои у прохода): сверяются с отражением.
    std::span<const UniformLayout* const> layouts{};
};

struct ShaderBuildResult {
    std::optional<rhi::ShaderDesc> desc{};
    std::vector<ShaderMessage> errors{};
    // Подключённые файлы обеих стадий, каждый один раз.
    std::vector<std::string> includes{};
};

// Весь путь шейдера до устройства: компиляция обеих стадий, отражение,
// профиль, сверка блоков с C++. Ошибки всех шагов вместе.
YQLORA_IMPORT_API ShaderBuildResult buildShader(ShaderCompiler& compiler, const ShaderBuildRequest& request);

// То же для встроенных шейдеров (движка, редактора): их ошибка - ошибка
// сборки программы, поэтому std::runtime_error со всеми сообщениями.
YQLORA_IMPORT_API rhi::ShaderDesc buildBuiltinShader(ShaderCompiler& compiler, const ShaderBuildRequest& request);

} // namespace yqlora
