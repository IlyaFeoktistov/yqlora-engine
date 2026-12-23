#pragma once

#include "yqlora/import/ImportExport.hpp"
#include "yqlora/rhi/ShaderReflection.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace yqlora {

// Ошибки отражения по одной на нарушение; пусто - шейдер в профиле. Ресурсы
// не из профиля (storage-буферы, image, отдельные сэмплеры) отвергает
// уже reflectShader: в отражении им нет места.
YQLORA_IMPORT_API std::vector<std::string> checkShaderProfile(const rhi::ShaderReflection& reflection);

// Отражение двух стадий SPIR-V вместе. Ресурс, объявленный в обеих стадиях
// по-разному, и ресурсы вне профиля - ошибки в errors.
struct ShaderReflectResult {
    rhi::ShaderReflection reflection{};
    std::vector<std::string> errors{};
};

YQLORA_IMPORT_API ShaderReflectResult
reflectShader(std::span<const std::uint32_t> vertex, std::span<const std::uint32_t> fragment);

} // namespace yqlora
