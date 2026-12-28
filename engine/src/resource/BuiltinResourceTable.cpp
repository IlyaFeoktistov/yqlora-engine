#include "yqlora/resource/BuiltinResourceTable.hpp"

#include "yqlora/material/MaterialData.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/render/BuiltinMeshes.hpp"
#include "yqlora/render/BuiltinTextures.hpp"
#include "yqlora/shader/BuiltinShaders.hpp"
#include "yqlora/shader/EngineShaderPack.hpp"
#include "yqlora/text/FontData.hpp"

#include "EmbeddedFont.hpp"

#include <algorithm>
#include <vector>

namespace yqlora {

namespace {

// Поля шейдера Blockout, которые задают встроенные материалы.
constexpr char kBaseColorField[] = "baseColor";
constexpr char kLineColorField[] = "lineColor";
// Поле и карта шейдера Decal, которые задаёт декаль по умолчанию: тёмное
// пятно (sRGB, альфа - покрытие) по мягкому кругу картинки частиц.
constexpr char kDecalColorField[] = "baseColor";
constexpr char kDecalColorMap[] = "baseColorMap";
constexpr Vec4 kDefaultDecalColor{0.12f, 0.1f, 0.08f, 0.85f};

// Встроенный материал частиц: шейдер, смешивание и мягкий круг.
struct ParticleMaterial {
    ResourceId id;
    std::string_view name;
    ResourceId shader;
    MaterialBlend blend;
};

constexpr ParticleMaterial kParticleMaterials[] = {
    {builtin::kDefaultParticleMaterial, "Particle", builtin::kParticleUnlitShader, MaterialBlend::Transparent},
    {builtin::kAdditiveParticleMaterial, "Particle Additive", builtin::kParticleUnlitShader, MaterialBlend::Additive},
    {builtin::kLitParticleMaterial, "Particle Lit", builtin::kParticleLitShader, MaterialBlend::Transparent},
};

// Материал блокаута: цвет клеток и линий в sRGB.
struct BlockoutColors {
    ResourceId id;
    std::string_view name;
    Vec3 base;
    Vec3 lines;
};

constexpr BlockoutColors kBlockoutMaterials[] = {
    {builtin::kBlockoutGreyMaterial, "Blockout Grey", {0.55f, 0.55f, 0.55f}, {0.35f, 0.35f, 0.35f}},
    {builtin::kBlockoutDarkMaterial, "Blockout Dark", {0.22f, 0.22f, 0.23f}, {0.4f, 0.4f, 0.42f}},
    {builtin::kBlockoutFloorMaterial, "Blockout Floor", {0.62f, 0.62f, 0.57f}, {0.4f, 0.4f, 0.36f}},
    {builtin::kBlockoutWallMaterial, "Blockout Wall", {0.5f, 0.53f, 0.58f}, {0.33f, 0.35f, 0.4f}},
    {builtin::kBlockoutOrangeMaterial, "Blockout Orange", {0.95f, 0.55f, 0.15f}, {0.6f, 0.32f, 0.05f}},
    {builtin::kBlockoutGreenMaterial, "Blockout Green", {0.35f, 0.7f, 0.35f}, {0.18f, 0.42f, 0.18f}},
    {builtin::kBlockoutBlueMaterial, "Blockout Blue", {0.3f, 0.5f, 0.85f}, {0.15f, 0.28f, 0.55f}},
    {builtin::kBlockoutRedMaterial, "Blockout Red", {0.85f, 0.25f, 0.22f}, {0.5f, 0.1f, 0.08f}},
};

} // namespace

std::span<const BuiltinResourceEntry> builtinResourceTable()
{
    static const std::vector<BuiltinResourceEntry> table = [] {
        std::vector<BuiltinResourceEntry> entries;
        for (const BuiltinMesh& mesh : builtinMeshes()) {
            entries.push_back({mesh.id, MeshData::kResourceKind, mesh.name, [make = mesh.make] {
                                   return std::shared_ptr<const void>(std::make_shared<const MeshData>(make()));
                               }});
        }
        for (const BuiltinShader& shader : builtinShaders()) {
            entries.push_back({shader.id, ShaderData::kResourceKind, shader.name, [&shader] {
                                   return std::shared_ptr<const void>(
                                       std::make_shared<const ShaderData>(engineBuiltinShader(shader.file))
                                   );
                               }});
        }

        // Материалы - значения по умолчанию своих шейдеров.
        const auto material = [](ResourceId shader) {
            return [shader] {
                return std::shared_ptr<const void>(
                    std::make_shared<const MaterialData>(MaterialData{.shader = shader})
                );
            };
        };
        entries.push_back(
            {builtin::kDefaultMaterial, MaterialData::kResourceKind, "Default", material(builtin::kStandardShader)}
        );
        entries.push_back(
            {builtin::kErrorMaterial, MaterialData::kResourceKind, "Error", material(builtin::kErrorShader)}
        );
        entries.push_back(
            {builtin::kDefaultSkyMaterial,
             MaterialData::kResourceKind,
             "Default Sky",
             material(builtin::kPhysicalSkyShader)}
        );
        entries.push_back(
            {builtin::kGradientSkyMaterial,
             MaterialData::kResourceKind,
             "Gradient Sky",
             material(builtin::kGradientSkyShader)}
        );

        for (const BlockoutColors& colors : kBlockoutMaterials) {
            entries.push_back(
                {colors.id, MaterialData::kResourceKind, colors.name, [colors] {
                     MaterialData grid{.shader = builtin::kBlockoutShader};
                     grid.values[kBaseColorField] = {colors.base.r, colors.base.g, colors.base.b, 1.0f};
                     grid.values[kLineColorField] = {colors.lines.r, colors.lines.g, colors.lines.b, 1.0f};

                     return std::shared_ptr<const void>(std::make_shared<const MaterialData>(grid));
                 }}
            );
        }
        for (const ParticleMaterial& particle : kParticleMaterials) {
            entries.push_back({particle.id, MaterialData::kResourceKind, particle.name, [particle] {
                                   MaterialData data{.shader = particle.shader, .blend = particle.blend};
                                   data.textures[std::string(kParticleTextureSlot)] = builtin::kDefaultParticleTexture;

                                   return std::shared_ptr<const void>(std::make_shared<const MaterialData>(data));
                               }});
        }
        entries.push_back({builtin::kDefaultDecalMaterial, MaterialData::kResourceKind, "Default Decal", [] {
                               MaterialData data{.shader = builtin::kDecalShader};
                               data.values[kDecalColorField] = {
                                   kDefaultDecalColor.r,
                                   kDefaultDecalColor.g,
                                   kDefaultDecalColor.b,
                                   kDefaultDecalColor.a,
                               };
                               data.textures[kDecalColorMap] = builtin::kDefaultParticleTexture;

                               return std::shared_ptr<const void>(std::make_shared<const MaterialData>(data));
                           }});
        entries.push_back({builtin::kDefaultTerrainMaterial, MaterialData::kResourceKind, "Default Terrain", [] {
                               return std::shared_ptr<const void>(
                                   std::make_shared<const MaterialData>(MaterialData{.shader = builtin::kTerrainShader})
                               );
                           }});
        for (const BuiltinTexture& texture : builtinTextures()) {
            entries.push_back({texture.id, TextureData::kResourceKind, texture.name, [make = texture.make] {
                                   return std::shared_ptr<const void>(std::make_shared<const TextureData>(make()));
                               }});
        }

        entries.push_back(
            {builtin::kDefaultFont, FontData::kResourceKind, "Noto Sans", [] {
                 const auto* bytes = reinterpret_cast<const char*>(fonts::kDefaultFontBytes);

                 return std::shared_ptr<const void>(std::make_shared<const FontData>(
                     FontData{.bytes = std::string(bytes, sizeof(fonts::kDefaultFontBytes)), .fallbacks = {}}
                 ));
             }}
        );

        entries.push_back({builtin::kDefaultPhysicsMaterial, PhysicsMaterialData::kResourceKind, "Default", [] {
                               return std::shared_ptr<const void>(std::make_shared<const PhysicsMaterialData>());
                           }});

        return entries;
    }();

    return table;
}

const BuiltinResourceEntry* findBuiltinResource(ResourceId id)
{
    const auto table = builtinResourceTable();
    const auto found = std::ranges::find(table, id, &BuiltinResourceEntry::id);

    return found != table.end() ? &*found : nullptr;
}

} // namespace yqlora
