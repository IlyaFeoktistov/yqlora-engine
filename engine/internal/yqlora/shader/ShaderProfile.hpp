#pragma once

#include "yqlora/rhi/ShaderReflection.hpp"

#include <cstdint>
#include <string_view>

namespace yqlora {

// Профиль шейдеров: то, что умеет каждый целевой API (см. rendering.md,
// раздел Shaders). Шейдер вне профиля отвергается при компиляции. Новая
// версия профиля - миграция файлов шейдеров проекта.
inline constexpr int kShaderProfileVersion = 2;

// Наборы ресурсов по частоте смены.
inline constexpr std::uint32_t kFrameSet = 0;
inline constexpr std::uint32_t kViewSet = 1;
inline constexpr std::uint32_t kMaterialSet = 2;
inline constexpr std::uint32_t kObjectSet = 3;

// Блок значений материала: только он и текстуры (привязки с 1) в наборе материала.
inline constexpr std::string_view kMaterialBlockName = "Material";
inline constexpr rhi::BindingSlot kMaterialBlockSlot{kMaterialSet, 0};

// Входы вершин по постоянным местам.
inline constexpr std::uint32_t kPositionLocation = 0;
inline constexpr std::uint32_t kNormalLocation = 1;
inline constexpr std::uint32_t kUv0Location = 2;
// Как TANGENT в glTF: vec4, w - знак бинормали.
inline constexpr std::uint32_t kTangentLocation = 3;
// Входы экземпляра частицы (particles.glsl, ParticleInstance): после
// входов вершин меша, ведь у частицы-меша есть и те и другие.
inline constexpr std::uint32_t kParticlePositionSizeLocation = 4;
inline constexpr std::uint32_t kParticleColorLocation = 5;
inline constexpr std::uint32_t kParticleVelocityRotationLocation = 6;
inline constexpr std::uint32_t kParticleFrameLifeLocation = 7;
// Второй поток вершин меша со скином (VertexSkin): номера костей и веса.
inline constexpr std::uint32_t kJointsLocation = 8;
inline constexpr std::uint32_t kWeightsLocation = 9;
// Вход экземпляра ландшафта (terrain.glsl, TerrainInstance): четверть узла.
inline constexpr std::uint32_t kTerrainQuadrantLocation = 10;
// Входы экземпляра меша (MeshInstance, вариант YQLORA_INSTANCED): три
// строки аффинной матрицы в осях владельца и оттенок.
inline constexpr std::uint32_t kInstanceRow0Location = 11;
inline constexpr std::uint32_t kInstanceRow1Location = 12;
inline constexpr std::uint32_t kInstanceRow2Location = 13;
inline constexpr std::uint32_t kInstanceTintLocation = 14;
// Последнее место входов вершин профиля.
inline constexpr std::uint32_t kLastVertexInputLocation = kInstanceTintLocation;

// Текстур на шейдер: столько дают на стадию все настольные видеокарты с
// OpenGL 3.3 и новее (сам стандарт обещает 16, а освещению кадра их мало).
inline constexpr std::size_t kMaxShaderTextures = 32;
// Предел OpenGL 3.3.
inline constexpr std::uint32_t kMaxUniformBlockSize = 16 * 1024;
// Вариант шейдера для мешей со скином: вершина гнётся матрицами костей
// блока Skin (standard.glsl, shadow/depth.vert).
inline constexpr char kSkinnedDefine[] = "YQLORA_SKINNED";
// Вариант шейдера для меша экземплярами: вершина идёт матрицей экземпляра,
// потом матрицей владельца (standard.glsl, shadow/depth.vert).
inline constexpr char kInstancedDefine[] = "YQLORA_INSTANCED";
// Костей в блоке Skin: столько матриц влезает в наименьший блок uniform,
// который даёт любая видеокарта профиля (YQLORA_MAX_BONES в uniforms.glsl).
inline constexpr std::size_t kMaxSkinBones = kMaxUniformBlockSize / (16 * sizeof(float));

} // namespace yqlora
