#pragma once

#include "yqlora/core/Export.hpp"
#include "yqlora/reflection/EnumNames.hpp"
#include "yqlora/resource/ResourceKinds.hpp"
#include "yqlora/rhi/Pipeline.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace yqlora {

// Расширение файла шейдера проекта: обе стадии в одном файле.
inline constexpr std::string_view kShaderFileExtension = ".yshader";

// Чем стоит текстура материала, пока её не выбрали.
enum class DefaultTexture : std::uint8_t {
    White,
    Black,
    // (0.5, 0.5, 1): нормаль, не меняющая поверхность.
    Normal,
};

// Что рисует шейдер. Шейдер неба - тот, что подключает <yqlora/sky.glsl>:
// его материал годится только в небо окружения, а слот меша с ним
// рисуется материалом Error. Шейдер частиц подключает
// <yqlora/particles.glsl>: им рисует эмиттер, вершины он строит сам из
// данных экземпляров.
enum class ShaderKind : std::uint8_t {
    Surface,
    Sky,
    Particle,
    // Свой эффект постобработки (post.glsl): рисуется по всему кадру.
    Post,
    // Декаль (decal.glsl): её поверхность запекается в слои декалей, а
    // ложится она в шейдере поверхности.
    Decal,
    // Ландшафт (terrain.glsl): вершины строит из карты высот по четвертям
    // узлов (TerrainInstance), поверхность - из слоёв по их весам.
    Terrain,
};

} // namespace yqlora

// Так их пишут в пометке default() шейдера.
YQLORA_ENUM_NAMES(yqlora::DefaultTexture, "white", "black", "normal")

namespace yqlora {

// Поле блока Material: место из отражения, вид в инспекторе из пометок.
struct MaterialField {
    std::string name{};
    rhi::ValueType type = rhi::ValueType::Other;
    std::uint32_t offset = 0;
    std::uint32_t size = 0;
    // Выбор цвета; значение в sRGB, шейдер получает линейное (альфа как есть).
    bool color = false;
    std::optional<float> min{};
    std::optional<float> max{};
    // Целое поле - номер варианта: подписи вариантов (ключ перевода или сам
    // текст) по порядку, в инспекторе - список. Пусто - обычное число.
    std::vector<std::string> options{};
    // По числу компонент типа; без default - нули.
    std::vector<float> defaultValue{};
    std::string label{};
    // Подсказка в инспекторе материала: ключ перевода или сам текст.
    std::string tooltip{};
    bool hidden = false;

    bool operator==(const MaterialField&) const = default;
};

// Текстура набора материала.
struct MaterialTexture {
    std::string name{};
    rhi::BindingSlot slot{};
    rhi::TextureDimension dimension = rhi::TextureDimension::Texture2D;
    DefaultTexture defaultTexture = DefaultTexture::White;
    std::string label{};
    // Подсказка в инспекторе материала: ключ перевода или сам текст.
    std::string tooltip{};
    bool hidden = false;

    bool operator==(const MaterialTexture&) const = default;
};

// Ресурс шейдера (.yshader и встроенные): готовое для устройства описание
// и раскладка материала. Материал задаёт значения по именам полей. Собирает
// его buildShaderData (ShaderDataBuild.hpp).
struct ShaderData {
    static constexpr std::string_view kResourceKind = kinds::kShader;

    rhi::ShaderDesc desc{};
    ShaderKind kind = ShaderKind::Surface;
    // У шейдера неба: он же с определением YQLORA_SKY_CAPTURE, для захвата
    // неба в освещение (без того, что дают источники, например диска солнца).
    std::optional<rhi::ShaderDesc> captureDesc{};
    // У шейдера неба с clouds.glsl: он же с определением YQLORA_SKY_CLOUDS,
    // облака вдоль луча для прохода облаков (CloudsPass).
    std::optional<rhi::ShaderDesc> cloudsDesc{};
    // У поверхностного шейдера: он же с определением YQLORA_DEPTH, для карт
    // теней материалов с альфа-тестом (kAlphaCutoffField).
    std::optional<rhi::ShaderDesc> depthDesc{};
    // У поверхностного шейдера: он же и его вариант глубины с определением
    // YQLORA_SKINNED, для мешей со скином (MeshSkin).
    std::optional<rhi::ShaderDesc> skinnedDesc{};
    std::optional<rhi::ShaderDesc> skinnedDepthDesc{};
    // У поверхностного шейдера: он же с определением YQLORA_VELOCITY (и со
    // скином), для векторов движения (DepthPrepass).
    std::optional<rhi::ShaderDesc> velocityDesc{};
    std::optional<rhi::ShaderDesc> skinnedVelocityDesc{};
    // У поверхностного шейдера: он же, его вариант глубины и векторов
    // движения с определением YQLORA_INSTANCED, для мешей экземплярами
    // (DrawItem::instances).
    std::optional<rhi::ShaderDesc> instancedDesc{};
    std::optional<rhi::ShaderDesc> instancedDepthDesc{};
    std::optional<rhi::ShaderDesc> instancedVelocityDesc{};
    // У поверхностного шейдера: он же с определением YQLORA_IMPOSTOR_CAPTURE,
    // поверхность вместо света для запекания импостера (ImpostorBaker).
    std::optional<rhi::ShaderDesc> impostorDesc{};
    // Размер блока Material; 0 - блока нет.
    std::uint32_t materialSize = 0;
    // В порядке объявления в шейдере.
    std::vector<MaterialField> fields{};
    std::vector<MaterialTexture> textures{};

    // Все варианты по порядку: так их пишет и читает кэш.
    std::array<std::optional<rhi::ShaderDesc>*, 11> variants()
    {
        return {
            &captureDesc,
            &cloudsDesc,
            &depthDesc,
            &skinnedDesc,
            &skinnedDepthDesc,
            &velocityDesc,
            &skinnedVelocityDesc,
            &instancedDesc,
            &instancedDepthDesc,
            &instancedVelocityDesc,
            &impostorDesc,
        };
    }

    std::array<const std::optional<rhi::ShaderDesc>*, 11> variants() const
    {
        return {
            &captureDesc,
            &cloudsDesc,
            &depthDesc,
            &skinnedDesc,
            &skinnedDepthDesc,
            &velocityDesc,
            &skinnedVelocityDesc,
            &instancedDesc,
            &instancedDepthDesc,
            &instancedVelocityDesc,
            &impostorDesc,
        };
    }

    YQLORA_API const MaterialField* findField(std::string_view name) const;
    YQLORA_API const MaterialTexture* findTexture(std::string_view name) const;

    bool operator==(const ShaderData&) const = default;
};

} // namespace yqlora
