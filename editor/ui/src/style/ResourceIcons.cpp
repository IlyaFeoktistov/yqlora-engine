#include "yqlora/editor/ui/style/ResourceIcons.hpp"

#include "yqlora/editor/ui/style/Icons.hpp"

#include "yqlora/ai/BehaviorTree.hpp"
#include "yqlora/animation/Animation.hpp"
#include "yqlora/audio/AcousticProbeData.hpp"
#include "yqlora/audio/AudioClip.hpp"
#include "yqlora/editor/ProjectFiles.hpp"
#include "yqlora/foliage/FoliageData.hpp"
#include "yqlora/i18n/Translation.hpp"
#include "yqlora/material/MaterialData.hpp"
#include "yqlora/model/ModelData.hpp"
#include "yqlora/noise/NoiseFile.hpp"
#include "yqlora/particles/ParticleEffect.hpp"
#include "yqlora/physics/PhysicsMaterialData.hpp"
#include "yqlora/render/ColorLut.hpp"
#include "yqlora/render/MeshData.hpp"
#include "yqlora/render/SkinData.hpp"
#include "yqlora/render/TextureData.hpp"
#include "yqlora/scene/Prefab.hpp"
#include "yqlora/scene/SceneSerializer.hpp"
#include "yqlora/shader/ShaderData.hpp"
#include "yqlora/terrain/TerrainData.hpp"
#include "yqlora/text/FontData.hpp"
#include "yqlora/ui/Theme.hpp"

#include <algorithm>
#include <utility>

namespace yqlora::editor {

namespace {

constexpr std::pair<std::string_view, const char*> kIcons[] = {
    {kFolderKind, icons::kFolder},
    {kCppScriptKind, icons::kCodeFile},
    {SceneSerializer::kResourceKind, icons::kScene},
    {Prefab::kResourceKind, icons::kPrefab},
    {ModelData::kResourceKind, icons::kModelFile},
    {MeshData::kResourceKind, icons::kMesh},
    {TextureData::kResourceKind, icons::kImageFile},
    {kNoiseTextureKind, icons::kImageFile},
    {NoiseData::kResourceKind, icons::kNoiseFile},
    {ShaderData::kResourceKind, icons::kShaderFile},
    {kSkyShaderKind, icons::kSkyShader},
    {kParticleShaderKind, icons::kParticleEffectFile},
    {kPostShaderKind, icons::kPostProcessVolume},
    {kDecalShaderKind, icons::kDecal},
    {kDecalMaterialKind, icons::kDecal},
    {kTerrainShaderKind, icons::kTerrainFile},
    {kTerrainMaterialKind, icons::kTerrainFile},
    {kMainMenuKind, icons::kPrefab},
    {kPauseMenuKind, icons::kPrefab},
    {kSettingsMenuKind, icons::kPrefab},
    {MaterialData::kResourceKind, icons::kMaterialFile},
    {PhysicsMaterialData::kResourceKind, icons::kPhysicsMaterial},
    {TerrainData::kResourceKind, icons::kTerrainFile},
    {TerrainLayerData::kResourceKind, icons::kTerrainLayer},
    {FoliageData::kResourceKind, icons::kFoliage},
    {FontData::kResourceKind, icons::kFontFile},
    {ThemeData::kResourceKind, icons::kThemeFile},
    {TranslationData::kResourceKind, icons::kTranslationFile},
    {ColorLutData::kResourceKind, icons::kColorLutFile},
    {ParticleEffectData::kResourceKind, icons::kParticleEffectFile},
    {AnimationData::kResourceKind, icons::kAnimationFile},
    {BehaviorTreeData::kResourceKind, icons::kBehaviorTreeFile},
    {SkinData::kResourceKind, icons::kMeshSkin},
    {AudioClipData::kResourceKind, icons::kAudioFile},
    {AcousticProbeData::kResourceKind, icons::kAcousticProbes},
};

} // namespace

const char* resourceIcon(std::string_view kind)
{
    const auto found = std::ranges::find(kIcons, kind, &std::pair<std::string_view, const char*>::first);

    return found != std::end(kIcons) ? found->second : icons::kFile;
}

} // namespace yqlora::editor
