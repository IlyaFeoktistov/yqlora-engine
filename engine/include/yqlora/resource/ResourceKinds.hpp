#pragma once

#include <string_view>

// Виды ресурсов: по ним поле ссылки знает, что ему подходит
// (PropertyAttributes::resourceKind), а загрузчик - что он даёт. Один список
// для движка, редактора и скриптов игры: типы данных берут вид отсюда
// (MaterialData::kResourceKind == kinds::kMaterial).
namespace yqlora::kinds {

inline constexpr std::string_view kMesh = "mesh";
inline constexpr std::string_view kModel = "model";
inline constexpr std::string_view kTexture = "texture";
inline constexpr std::string_view kShader = "shader";
inline constexpr std::string_view kMaterial = "material";
inline constexpr std::string_view kScene = "scene";
inline constexpr std::string_view kPrefab = "prefab";
inline constexpr std::string_view kPhysicsMaterial = "physicsMaterial";
inline constexpr std::string_view kFont = "font";
inline constexpr std::string_view kTheme = "theme";
inline constexpr std::string_view kTranslation = "translation";
inline constexpr std::string_view kParticleEffect = "particleEffect";
inline constexpr std::string_view kAudioClip = "audioClip";
inline constexpr std::string_view kAcousticProbes = "acousticProbes";
inline constexpr std::string_view kAnimation = "animation";
inline constexpr std::string_view kSkin = "skin";
inline constexpr std::string_view kNavigationMesh = "navigationMesh";
inline constexpr std::string_view kBehaviorTree = "behaviorTree";
inline constexpr std::string_view kColorLut = "colorLut";
inline constexpr std::string_view kTerrain = "terrain";
inline constexpr std::string_view kTerrainLayer = "terrainLayer";
inline constexpr std::string_view kImpostor = "impostor";
inline constexpr std::string_view kImpostorSet = "impostorSet";
inline constexpr std::string_view kFoliage = "foliage";
inline constexpr std::string_view kNoise = "noise";

// Ресурс вида kind годится полю вида fieldKind: тот же вид, а полю префаба -
// ещё и модель (модель - префаб, который только читается из файла).
constexpr bool fitsKind(std::string_view kind, std::string_view fieldKind)
{
    return kind == fieldKind || (fieldKind == kPrefab && kind == kModel);
}

} // namespace yqlora::kinds

// Назначения: какие ресурсы одного вида годятся полю
// (PropertyAttributes::resourceUse). Пусто - любой ресурс вида.
namespace yqlora::uses {

// Материал с шейдером неба: небо окружения.
inline constexpr std::string_view kSkyMaterial = "skyMaterial";
// Материал с шейдером поверхности: слоты меша.
inline constexpr std::string_view kSurfaceMaterial = "surfaceMaterial";
// Материал с шейдером частиц: эффект частиц.
inline constexpr std::string_view kParticleMaterial = "particleMaterial";
// Материал своего эффекта постобработки (шейдер с post.glsl).
inline constexpr std::string_view kPostMaterial = "postMaterial";
// Материал декали (шейдер с decal.glsl).
inline constexpr std::string_view kDecalMaterial = "decalMaterial";
// Материал ландшафта (шейдер с terrain.glsl).
inline constexpr std::string_view kTerrainMaterial = "terrainMaterial";

} // namespace yqlora::uses

namespace yqlora {

// Вид ресурса для полей Ref<TextureAsset>, Ref<FontAsset>,
// Ref<MaterialAsset>, Ref<AudioClipAsset> и Ref<AcousticProbesAsset> в
// открытых типах: сами данные текстур, шрифтов, материалов, звуков и
// запечённых проб - внутренние типы движка.
struct TextureAsset {
    static constexpr std::string_view kResourceKind = kinds::kTexture;
};

struct FontAsset {
    static constexpr std::string_view kResourceKind = kinds::kFont;
};

struct MaterialAsset {
    static constexpr std::string_view kResourceKind = kinds::kMaterial;
};

// Меш: встроенный или из файла модели (сами вершины - внутренний тип).
struct MeshAsset {
    static constexpr std::string_view kResourceKind = kinds::kMesh;
};

struct AudioClipAsset {
    static constexpr std::string_view kResourceKind = kinds::kAudioClip;
};

struct AcousticProbesAsset {
    static constexpr std::string_view kResourceKind = kinds::kAcousticProbes;
};

// Таблица цветокоррекции из файла .cube (ColorGrading::lut).
struct ColorLutAsset {
    static constexpr std::string_view kResourceKind = kinds::kColorLut;
};

// Ресурс ландшафта (.yterrain): сами карты - внутренний тип движка.
struct TerrainAsset {
    static constexpr std::string_view kResourceKind = kinds::kTerrain;
};

struct FoliageAsset {
    static constexpr std::string_view kResourceKind = kinds::kFoliage;
};

// Шум из файла .ynoise: его настройки (NoiseSettings).
struct NoiseAsset {
    static constexpr std::string_view kResourceKind = kinds::kNoise;
};

struct NavigationMeshAsset {
    static constexpr std::string_view kResourceKind = kinds::kNavigationMesh;
};

} // namespace yqlora
